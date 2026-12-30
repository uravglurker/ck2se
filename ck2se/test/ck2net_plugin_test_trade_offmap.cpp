// The trade_route, offmap_power, offmap_policy and offmap_status content kinds: descriptors,
// fields, constructors, registry inserts/finders, create-only refusals, modify-existing and the
// token-scan 2-arg finder.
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

unsigned char TByte(void* object, std::size_t offset) {
    return static_cast<unsigned char*>(object)[offset];
}

int TVectorCount(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    unsigned char* end = nullptr;
    unsigned char* cap = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    std::memcpy(&end, base + 8, sizeof(end));
    std::memcpy(&cap, base + 16, sizeof(cap));
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>((end - begin) / 4);
}

std::int32_t TVectorAt(void* object, std::size_t offset, int index) {
    auto* base = static_cast<unsigned char*>(object) + offset;
    unsigned char* begin = nullptr;
    std::memcpy(&begin, base + 0, sizeof(begin));
    std::int32_t value = 0;
    if (begin == nullptr || index < 0) return 0;
    std::memcpy(&value, begin + static_cast<std::size_t>(index) * 4, 4);
    return value;
}

struct FieldList {
    ck2net::content::DeclaredField fields[32] = {};
    const char* items[8][4] = {};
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

void RunTradeRouteOffmapTests(HMODULE module) {
    std::printf("\n[trade_route / offmap_power / offmap_policy / offmap_status]\n");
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
    auto tradeRouteObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_TradeRouteObject"));
    auto offmapPowerObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_OffmapPowerObject"));
    auto offmapPolicyObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_OffmapPolicyObject"));
    auto offmapStatusObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_OffmapStatusObject"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              setContentRva != nullptr && tradeRouteObject != nullptr && offmapPowerObject != nullptr &&
              offmapPolicyObject != nullptr && offmapStatusObject != nullptr,
          "the trade_route and offmap content seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || setContentRva == nullptr ||
        tradeRouteObject == nullptr ||
        offmapPowerObject == nullptr || offmapPolicyObject == nullptr ||
        offmapStatusObject == nullptr)
        return;

    setContentRva(0x185a6d8u, OffmapPowerStandInSentinelCell());

    // Descriptors and fields.
    {
        const Ck2NetKindDesc& route = trade_route::kKind;
        Check(route.size == 0x880u && route.ctor == 18351u && route.loader == 18373u &&
                  route.shape == Ck2NetShape::A1 && route.find == Ck2NetFind::NameHash &&
                  route.findId == 18382u && route.insert.kind == Ck2NetInsert::HashVector &&
                  route.insert.helper == 18381u && route.insert.push == 2710u &&
                  route.registry.count == 0x10u && route.registry.begin == 0x20u &&
                  route.nameOffset == 0x18u && route.save == Ck2NetSave::None &&
                  route.fieldCount == 6u,
              "descriptor: trade_route is A1 hash+vector behind DAT_141667538, name at +0x18, "
              "insert 18381, find 18382, save none, 6 field rows");
        const Ck2NetKindDesc& power = offmap_power::kKind;
        Check(power.size == 0x508u && power.ctor == 15554u && power.loader == 15561u &&
                  power.shape == Ck2NetShape::A2 && power.find == Ck2NetFind::TokenScan &&
                  power.findId == 15563u && power.insert.kind == Ck2NetInsert::Vector &&
                  power.registry.begin == 0u && power.registry.end == 8u &&
                  power.nameOffset == 0x20u && power.save == Ck2NetSave::Name &&
                  std::strcmp(power.ctorArgs, "$id") == 0 && power.fieldCount == 26u,
              "descriptor: offmap_power is A2 vector + 2-arg token-scan 15563, $id ctor, name "
              "offset 0x20 token id, save name, 26 field rows");
        const Ck2NetKindDesc& policy = offmap_policy::kKind;
        const Ck2NetKindDesc& status = offmap_status::kKind;
        Check(policy.size == 0x440u && policy.ctor == 15264u && policy.loader == 7420u &&
                  policy.dirIndex == 0x41u && policy.shape == Ck2NetShape::A1 &&
                  policy.find == Ck2NetFind::NameHash && policy.findId == 4122u &&
                  policy.insert.helper == 4121u && policy.registry.count == 0x18u &&
                  policy.nameOffset == 0x368u && policy.save == Ck2NetSave::Name &&
                  policy.fieldCount == 4u && status.loader == 7423u &&
                  status.dirIndex == 0x42u && status.fieldCount == 4u &&
                  status.nameOffset == 0x368u,
              "descriptor: offmap_policy/offmap_status are A1 hash+vector behind DAT_14185A8C0/"
              "DAT_14185A8C8 (fill/insert 4121, find 4122), name at +0x368, save name, 4 rows");
        Check(FieldNamed(route, "wealth") != nullptr && FieldNamed(route, "start") != nullptr &&
                  (FieldNamed(route, "start")->access & kCreateOnly) != 0 &&
                  FieldNamed(route, "path") != nullptr &&
                  FieldNamed(power, "name")->offset == 0x28u &&
                  FieldNamed(power, "policies")->type == Ck2NetValueType::TokenList &&
                  FieldNamed(power, "currency_gain")->type == Ck2NetValueType::TokenId &&
                  FieldNamed(policy, "flags")->type == Ck2NetValueType::TokenList &&
                  FieldNamed(policy, "is_visible")->type == Ck2NetValueType::ClauseTrigger,
              "fields: milli trade-route scalars, create-only start, offmap token-id/date/clause "
              "rows");
    }

    // Trade route create: milli scalars, modifier block at +0x50 and the start int list.
    {
        ResetTradeOffmapStandIn();
        setContentRegistry(TradeRouteStandInSlot());
        clearPending();
        resetApplied();
        void* shipped = SeedTradeRouteStandIn("shipped_route");
        const char* startItems[2] = {"811", "840"};
        FieldList fields;
        fields.Int("wealth", 7000);
        fields.Int("wealth_change", 3000);
        fields.Int("multiplier", 1250);
        fields.List("start", startItems, 2);
        fields.Float("castle_tax_modifier", 0.05f);
        Check(shipped != nullptr &&
                  declareContent("trade_route", "testmod", "probe_route", 0, 0, fields.fields,
                                 fields.count) == 1,
              "create trade_route: the declaration records");
        applyContent();
        void* object = tradeRouteObject("probe_route");
        Check(object != nullptr && TradeRouteStandInVectorCount() == 2 &&
                  TradeRouteStandInVectorAt(1) == object && g_tradeRouteCtorCalls == 2,
              "create trade_route: the route is appended after the shipped one via the A1 "
              "insert and answers the name hash finder");
        if (object != nullptr) {
            Check(TString(object, 0x18) == "probe_route" && TWord(object, 0x40) == 7000 &&
                      TWord(object, 0x44) == 3000 && TWord(object, 0x4c) == 1250 &&
                      TWord(object, 0x50 + 0x28 + 13 * 4) == 50 &&
                      TByte(object, 0x50 + 0x391) == 0 && TVectorCount(object, 0x798) == 2 &&
                      TVectorAt(object, 0x798, 0) == 811 && TVectorAt(object, 0x798, 1) == 840,
                  "create trade_route: name, milli wealth/wealth_change/multiplier, the +0x50 "
                  "modifier slot and the +0x798 start int vector land at their offsets");
        }
        clearPending();
        resetApplied();

        ResetTradeOffmapStandIn();
        setContentRegistry(TradeRouteStandInSlot());
        void* existing = SeedTradeRouteStandIn("shipped_route");
        FieldList modify;
        modify.Int("wealth", 8000);
        Check(declareContent("trade_route", "testmod", "shipped_route", 0, 0, modify.fields,
                             modify.count) == 1,
              "modify trade_route: the existing route scalar records");
        applyContent();
        Check(tradeRouteObject("shipped_route") == existing &&
                  TradeRouteStandInVectorCount() == 1 && g_tradeRouteCtorCalls == 1 &&
                  TWord(existing, 0x40) == 8000 &&
                  PluginLogged("written into the object the registry already answers"),
              "modify trade_route: wealth is written onto the existing route and nothing is "
              "inserted");
        clearPending();
        resetApplied();

        ResetTradeOffmapStandIn();
        setContentRegistry(TradeRouteStandInSlot());
        void* seeded = SeedTradeRouteStandIn("shipped_route");
        FieldList createOnly;
        createOnly.List("start", startItems, 2);
        Check(declareContent("trade_route", "testmod", "shipped_route", 0, 0,
                             createOnly.fields, createOnly.count) == 1,
              "create-only trade_route: the start declaration records");
        applyContent();
        Check(seeded != nullptr &&
                  PluginLogged("field 'start' cannot change on an existing definition "
                               "(create-only)"),
              "create-only trade_route: start on an existing route is refused one line");
        clearPending();
        resetApplied();

        FieldList path;
        path.Text("path", "811");
        Check(declareContent("trade_route", "testmod", "path_route", 0, 0, path.fields,
                             path.count) == 0 &&
                  PluginLogged("field 'path' is a vector of 0x30-byte int-vector blocks"),
              "refusal trade_route: path is refused first cut one line");
        clearPending();
        resetApplied();
    }

    // Offmap policy and status: shared 0x440 object, frame/flags/static_modifier_cap and the
    // flags vector; name/desc stay untouched on modify.
    {
        ResetTradeOffmapStandIn();
        setContentRegistry(OffmapPolicyStandInSlot());
        clearPending();
        resetApplied();
        void* shipped = SeedOffmapPolicyStandIn("china_open");
        const char* flagItems[3] = {"disallow_interactions", "disallow_troops",
                                    "disallow_interactions"};
        FieldList fields;
        fields.Int("frame", 2);
        fields.Int("static_modifier_cap", 0);
        fields.List("flags", flagItems, 3);
        fields.Float("castle_tax_modifier", 0.1f);
        Check(shipped != nullptr &&
                  declareContent("offmap_policy", "testmod", "probe_policy", 0, 0, fields.fields,
                                 fields.count) == 1,
              "create offmap_policy: the declaration records");
        applyContent();
        void* object = offmapPolicyObject("probe_policy");
        Check(object != nullptr && OffmapPolicyStandInVectorCount() == 2 &&
                  OffmapPolicyStandInVectorAt(1) == object,
              "create offmap_policy: the policy is appended after the shipped one and answers the "
              "name hash finder");
        if (object != nullptr) {
            Check(TString(object, 0x368) == "probe_policy" && TWord(object, 0x438) == 2 &&
                      TWord(object, 0x418) == 0 && TWord(object, 0x28 + 13 * 4) == 100 &&
                      TByte(object, 0x391) == 0 && TVectorCount(object, 0x420) == 2 &&
                      TVectorAt(object, 0x420, 0) != TVectorAt(object, 0x420, 1),
                  "create offmap_policy: name, frame, static_modifier_cap, the shared modifier "
                  "slot and the deduplicated flags int vector land at their offsets");
        }
        clearPending();
        resetApplied();

        ResetTradeOffmapStandIn();
        setContentRegistry(OffmapPolicyStandInSlot());
        void* existing = SeedOffmapPolicyStandIn("china_open");
        const char* moreFlags[1] = {"disallow_troops"};
        FieldList modify;
        modify.Int("frame", 3);
        modify.List("flags", moreFlags, 1);
        Check(declareContent("offmap_policy", "testmod", "china_open", 0, 0, modify.fields,
                             modify.count) == 1,
              "modify offmap_policy: frame and flags record");
        applyContent();
        Check(offmapPolicyObject("china_open") == existing &&
                  OffmapPolicyStandInVectorCount() == 1 &&
                  TWord(existing, 0x438) == 3 && TVectorCount(existing, 0x420) == 1 &&
                  TString(existing, 0x368) == "china_open" &&
                  PluginLogged("written into the object the registry already answers"),
              "modify offmap_policy: frame and flags are written in place, the name is unchanged, "
              "nothing is inserted");
        clearPending();
        resetApplied();

        ResetTradeOffmapStandIn();
        setContentRegistry(OffmapStatusStandInSlot());
        void* shippedStatus = SeedOffmapStatusStandIn("china_unrest");
        const char* statusFlags[1] = {"disallow_interactions"};
        FieldList statusFields;
        statusFields.Int("frame", 4);
        statusFields.Int("static_modifier_cap", 3);
        statusFields.List("flags", statusFlags, 1);
        Check(shippedStatus != nullptr &&
                  declareContent("offmap_status", "testmod", "probe_status", 0, 0,
                                 statusFields.fields, statusFields.count) == 1,
              "create offmap_status: the declaration records");
        applyContent();
        void* statusObject = offmapStatusObject("probe_status");
        Check(statusObject != nullptr && OffmapStatusStandInVectorCount() == 2 &&
                  TString(statusObject, 0x368) == "probe_status" &&
                  TWord(statusObject, 0x438) == 4 && TWord(statusObject, 0x418) == 3 &&
                  TVectorCount(statusObject, 0x420) == 1,
              "create offmap_status: frame, static_modifier_cap, flags and name land at their "
              "offsets and the name hash finder answers");
        clearPending();
        resetApplied();
    }

    // Offmap power: $id token identity, token-scan finder, strings/tokens/bools/tier and the
    // create-only policy/status token vectors; nested lists refused first cut.
    {
        ResetTradeOffmapStandIn();
        setContentRegistry(OffmapPowerStandInSlot());
        clearPending();
        resetApplied();
        void* shipped = SeedOffmapPowerStandIn("offmap_china");
        const char* policyItems[2] = {"china_open", "china_isolationist"};
        const char* statusItems[1] = {"china_stable"};
        FieldList fields;
        fields.Text("name", "probe_china");
        fields.Text("window_name", "probe_window");
        fields.Text("button_name", "probe_button");
        fields.Text("currency_name", "probe_currency");
        fields.Text("holder_title", "title_probe_emperor");
        fields.Text("governor_title", "e_probe_governor");
        fields.Text("government", "confucian_bureaucracy");
        fields.Text("sound", "probe_sound");
        fields.Text("currency_gain", "monthly_grace");
        fields.Text("non_aggression_modifier", "peace_deal_with_china");
        fields.Int("tier", 4);
        fields.Bool("currency_below_zero", true);
        fields.Bool("currency_reset_on_dynasty_change", true);
        fields.List("policies", policyItems, 2);
        fields.List("statuses", statusItems, 1);
        Check(shipped != nullptr &&
                  declareContent("offmap_power", "testmod", "probe_power", 0, 0, fields.fields,
                                 fields.count) == 1,
              "create offmap_power: the declaration records");
        applyContent();
        void* object = offmapPowerObject("probe_power");
        void* sentinel = OffmapPowerStandInSentinel();
        void* missed = OffmapPowerStandInFindRaw("missing_power");
        Check(object != nullptr && OffmapPowerStandInVectorCount() == 2 &&
                  OffmapPowerStandInVectorAt(1) == object && g_offmapPowerCtorCalls == 2 &&
                  sentinel != nullptr && missed == sentinel &&
                  offmapPowerObject("missing_power") == nullptr,
              "create offmap_power: the power is appended; the 2-arg token-scan finder answers "
              "the sentinel on a miss and the plugin rejects it (null, not modify-existing)");
        if (object != nullptr) {
            Check(TWord(object, 0x20) != 0 && TString(object, 0x28) == "probe_china" &&
                      TString(object, 0xa8) == "probe_window" &&
                      TString(object, 0xc8) == "probe_button" &&
                      TString(object, 0x48) == "probe_currency" &&
                      TString(object, 0x68) == "title_probe_emperor" &&
                      TString(object, 0x88) == "e_probe_governor" &&
                      TString(object, 0xe8) == "confucian_bureaucracy" &&
                      TString(object, 0x108) == "probe_sound" &&
                      TWord(object, 0x4f8) != 0x18e && TWord(object, 0x4fc) != 0x18e &&
                      TWord(object, 0x500) == 4 && TByte(object, 0x504) == 1 &&
                      TByte(object, 0x505) == 1 && TVectorCount(object, 0x2b8) == 2 &&
                      TVectorCount(object, 0x2d0) == 1,
                  "create offmap_power: strings, interned token ids, tier, bools and the policy/"
                  "status int-token vectors land at their offsets");
        }
        clearPending();
        resetApplied();

        ResetTradeOffmapStandIn();
        setContentRegistry(OffmapPowerStandInSlot());
        void* existing = SeedOffmapPowerStandIn("offmap_china");
        FieldList modify;
        modify.Text("window_name", "changed_window");
        modify.Int("tier", 3);
        Check(declareContent("offmap_power", "testmod", "offmap_china", 0, 0, modify.fields,
                             modify.count) == 1,
              "modify offmap_power: the existing power fields record");
        applyContent();
        Check(offmapPowerObject("offmap_china") == existing &&
                  OffmapPowerStandInVectorCount() == 1 && g_offmapPowerCtorCalls == 1 &&
                  TString(existing, 0xa8) == "changed_window" && TWord(existing, 0x500) == 3 &&
                  TWord(existing, 0x20) != 0 &&
                  PluginLogged("written into the object the registry already answers"),
              "modify offmap_power: window_name and tier are written onto the existing power, "
              "the block-name token stays and nothing is inserted");
        clearPending();
        resetApplied();

        ResetTradeOffmapStandIn();
        setContentRegistry(OffmapPowerStandInSlot());
        void* seeded = SeedOffmapPowerStandIn("offmap_china");
        FieldList createOnly;
        createOnly.List("policies", policyItems, 2);
        Check(declareContent("offmap_power", "testmod", "offmap_china", 0, 0,
                             createOnly.fields, createOnly.count) == 1,
              "create-only offmap_power: the policies declaration records");
        applyContent();
        Check(seeded != nullptr &&
                  PluginLogged("field 'policies' cannot change on an existing definition "
                               "(create-only)"),
              "create-only offmap_power: policies on an existing power is refused one line");
        clearPending();
        resetApplied();

        FieldList nested;
        nested.Int("holder_succession", 1);
        Check(declareContent("offmap_power", "testmod", "nested_power", 0, 0, nested.fields,
                             nested.count) == 0 &&
                  PluginLogged("field 'holder_succession' is a nested sub-object/pointer not "
                               "carried first cut"),
              "refusal offmap_power: holder_succession is refused first cut one line");
        clearPending();
        resetApplied();
    }

    setContentRva(0x185a6d8u, nullptr);
    setContentRegistry(nullptr);
    ResetTradeOffmapStandIn();
}

}  // namespace ck2net_test
