// The holding_type modify-only surface: the fixed 9-slot array behind DAT_1416674A0, the nine
// 0x78 objects (class word 0x18E, trigger clause at +0x10 vtable 0x140FF2D40, slot index +0x70),
// the token -> slot name lookup (FUN_140C37D50 + FUN_1409FA640), the trigger clause seam in
// Attach and Replace mode, the refusal of a new name and the refusal of any append path.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

const ck2net::Ck2NetFieldDesc* HoldField(const ck2net::Ck2NetKindDesc& kind,
                                         const char* script) {
    for (std::uint32_t index = 0; index < kind.fieldCount; ++index) {
        if (std::strcmp(kind.fields[index].script, script) == 0) return &kind.fields[index];
    }
    return nullptr;
}

int HoldChildren(void* object, std::size_t offset) {
    if (object == nullptr) return -1;
    auto* container = static_cast<unsigned char*>(object) + offset;
    auto** begin = *reinterpret_cast<void***>(container + 0x10);
    auto** end = *reinterpret_cast<void***>(container + 0x18);
    if (begin == nullptr || end == nullptr || end < begin) return 0;
    return static_cast<int>(end - begin);
}

std::uint32_t HoldWord(void* object, std::size_t offset) {
    std::uint32_t value = 0;
    if (object != nullptr)
        std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

void* HoldPointer(void* object, std::size_t offset) {
    void* value = nullptr;
    if (object != nullptr)
        std::memcpy(&value, static_cast<unsigned char*>(object) + offset, sizeof(value));
    return value;
}

}  // namespace

void RunHoldingTypeTests(HMODULE module) {
    std::printf("\n[holding_type: fixed 9 slots, modify-only trigger clause, name lookup]\n");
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
    auto holdingObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_HoldingTypeObject"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto destroyClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyHoldingTypeClauses"));
    auto clauseLive = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto readContent = reinterpret_cast<unsigned char (*)(const char*, void*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReadContent"));
    Check(declareContent != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              clearPending != nullptr && setContentRegistry != nullptr &&
              holdingObject != nullptr && setDefinitionClause != nullptr &&
              applyPendingClauses != nullptr && destroyClauses != nullptr &&
              clauseLive != nullptr && readContent != nullptr,
          "the holding_type content, lookup and clause seams are exported");
    if (declareContent == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        clearPending == nullptr || setContentRegistry == nullptr || holdingObject == nullptr ||
        setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        destroyClauses == nullptr || clauseLive == nullptr || readContent == nullptr)
        return;

    auto resetAll = [&]() {
        ResetHoldingTypeStandIn();
        setContentRegistry(HoldingTypeStandInSlot());
        clearPending();
        resetApplied();
    };

    // Every one of the nine objects keeps its slot index, class word, trigger class word and
    // non-null vtables; only the named slot may carry managed children.
    auto nineIntact = [&](int modifiedSlot, int expectedChildren) {
        for (int slot = 0; slot < 9; ++slot) {
            void* object = HoldingTypeStandInObject(slot);
            if (object == nullptr) return false;
            if (HoldWord(object, 0x70) != static_cast<std::uint32_t>(slot)) return false;
            if (HoldWord(object, 0x08) != 0x18eu) return false;
            if (HoldWord(object, 0x18) != 0x18eu) return false;
            if (HoldPointer(object, 0x00) == nullptr) return false;
            if (HoldPointer(object, 0x10) == nullptr) return false;
            const int children = HoldChildren(object, 0x10);
            if (slot == modifiedSlot) {
                if (children != expectedChildren) return false;
            } else if (children != 0) {
                return false;
            }
            if (holdingObject(nullptr) != nullptr) return false;
        }
        return true;
    };

    // Descriptor: fixed 9-slot array (shape B, slot insert refused), pointer cell 0x16674A0
    // dereferenced, no finder (hand token -> slot map), object 0x78, one clause row at +0x10.
    {
        const Ck2NetKindDesc& kind = holding_type::kKind;
        Check(kind.size == 0x78u && kind.loader == 17381u &&
                  kind.wrapper == Ck2NetWrapper::W3 && kind.dirIndex == 0x43u &&
                  kind.shape == Ck2NetShape::B && kind.insert.kind == Ck2NetInsert::Slot &&
                  kind.idRule == Ck2NetIdRule::SlotIndex && kind.idField == 0x70u &&
                  kind.ctor == 0u && kind.finaliser == 0u &&
                  kind.finaliserScope == Ck2NetScope::None && kind.save == Ck2NetSave::Name &&
                  kind.find == Ck2NetFind::None && kind.status == Ck2NetStatus::Proved &&
                  kind.registry.rva == 0x16674a0u && kind.registry.indirect == 1u &&
                  kind.registry.add == 0u && std::strcmp(kind.family, "holding_types") == 0,
              "descriptor: holding_type is shape B (fixed 9-slot array, insert=slot, id_rule "
              "slot_index +0x70), registry cell 0x16674a0 dereferenced, save name, no finder");
        Check(kind.fieldCount == 1u, "fields: holding_type carries the one trigger row");
        const Ck2NetFieldDesc* trigger = HoldField(kind, "trigger");
        Check(trigger != nullptr && trigger->offset == 0x10u && trigger->width == 0u &&
                  trigger->type == Ck2NetValueType::ClauseTrigger &&
                  (trigger->access & kMod) != 0 &&
                  std::strcmp(trigger->write, "clause-into-compound") == 0,
              "fields: trigger is the embedded 0x60 clause at +0x10, width 0, write "
              "clause-into-compound, mod access");
        const KindAudit audit = AuditKind(kind);
        Check(!audit.failed && audit.fieldCount == 1u && audit.checked == 1u &&
                  audit.unverifiable == 0u,
              "self-check: the holding_type layout audit passes with the trigger row checked");
    }

    // Name -> slot: the nine shipped names resolve to slots 0..8 through the interned token and
    // FUN_1409FA640; any other name is slot 9 and answers null.
    {
        resetAll();
        const char* names[9] = {"castle",      "city",   "temple", "trade_post", "family_palace",
                                "tribal",      "nomad",  "fort",   "hospital"};
        bool mapped = true;
        for (int slot = 0; slot < 9; ++slot) {
            void* object = holdingObject(names[slot]);
            if (object == nullptr || object != HoldingTypeStandInObject(slot)) mapped = false;
        }
        Check(mapped, "lookup: the nine shipped names map to slots 0..8 of the fixed array");
        Check(holdingObject("not_a_holding_type") == nullptr,
              "lookup: an unknown name maps to slot 9 and answers null");
        Check(nineIntact(-1, 0), "lookup: all nine objects keep their slot index, class word "
               "0x18E and trigger block untouched");
    }

    // modify existing: Attach adds the managed child to the slot's trigger (+0x10); the other
    // eight objects are untouched.
    {
        resetAll();
        const int liveBefore = clauseLive();
        void* object = HoldingTypeStandInObject(5); // tribal
        int body = 41;
        int state = 42;
        Check(setDefinitionClause("holding_type", "testmod", "tribal", "trigger", 0, &body,
                                  &state) == 1,
              "clause attach: the trigger clause install records");
        Check(applyPendingClauses() == 1,
              "clause attach: the clause seam applies one install");
        Check(holdingObject("tribal") == object && HoldChildren(object, 0x10) == 1 &&
                  nineIntact(5, 1) && clauseLive() == liveBefore + 1,
              "clause attach: tribal's trigger block at +0x10 holds the managed child and the "
              "other eight slots stay untouched");
        Check(destroyClauses(object) == 1 && clauseLive() == liveBefore,
              "clause attach: tearing the child down closes the clause live count");
    }

    // modify existing: Replace destroys the current children and installs the managed child as
    // the only child, on another slot, without touching the rest.
    {
        resetAll();
        const int liveBefore = clauseLive();
        void* object = HoldingTypeStandInObject(8); // hospital
        int body = 1;
        int state = 2;
        Check(setDefinitionClause("holding_type", "testmod", "hospital", "trigger", 0, &body,
                                  &state) == 1,
              "clause replace: the first (Attach) install records");
        Check(applyPendingClauses() == 1 && HoldChildren(object, 0x10) == 1 &&
                  clauseLive() == liveBefore + 1,
              "clause replace: the first install leaves one child");
        clearPending();
        resetApplied();
        Check(setDefinitionClause("holding_type", "testmod", "hospital", "trigger", 1, &body,
                                  &state) == 1,
              "clause replace: the Replace install records");
        Check(applyPendingClauses() == 1 && HoldChildren(object, 0x10) == 1 &&
                  clauseLive() == liveBefore + 1 && nineIntact(8, 1),
              "clause replace: Replace destroys the old child and installs the managed child as "
              "the only child");
        Check(destroyClauses(object) == 1 && clauseLive() == liveBefore,
              "clause replace: tearing the child down closes the clause live count");
    }

    // A new name is refused with one line: no holding type can be added (the fixed 9-slot
    // array). Nothing is installed and the nine objects are untouched.
    {
        resetAll();
        const int liveBefore = clauseLive();
        int body = 7;
        int state = 8;
        Check(setDefinitionClause("holding_type", "testmod", "probe_holding", "trigger", 1, &body,
                                  &state) == 1,
              "new name: the trigger install for an unknown name records");
        Check(applyPendingClauses() == 0 && holdingObject("probe_holding") == nullptr &&
                  PluginLogged("a holding type cannot be added (the fixed 9-slot array") &&
                  nineIntact(-1, 0) && clauseLive() == liveBefore,
              "new name: the seam refuses one line naming the fixed 9-slot array, installs "
              "nothing and leaves the nine objects untouched");
    }

    // No append path: the descriptor's slot insert is refused before anything is allocated.
    {
        resetAll();
        Check(declareContent("holding_type", "testmod", "castle", 0, 0, nullptr, 0) == 1,
              "no append: a holding_type declaration records");
        applyContent();
        Check(PluginLogged("slot insert is not implemented in this build") && nineIntact(-1, 0),
              "no append: the applier refuses slot insert one line and the nine objects stay "
              "untouched");
    }

    // Manifest choice: holding_type is modify-only and has no append window, so it is not a
    // /game/content manifest kind (the kind filter answers unknown, status 6).
    {
        int written = 0;
        Check(readContent("holding_types", nullptr, 0, &written) == 6,
              "manifest: holding_types is not a /game/content manifest kind; the kind filter "
              "answers unknown (6)");
    }

    setContentRegistry(nullptr);
    ResetHoldingTypeStandIn();
}

}  // namespace ck2net_test
