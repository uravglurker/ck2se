// The embedded modifier block on the modify-existing path: a declaration naming an object the
// registry already answers writes its block slots (has-value +0x391, slots at +0x28+4*slot)
// without wiping the slots the declaration leaves unsupplied.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

std::int32_t ReadSlot(const void* object, std::size_t slot) {
    std::int32_t value = 0;
    std::memcpy(&value, static_cast<const unsigned char*>(object) + 0x28 + slot * 4,
                sizeof(value));
    return value;
}

void WriteSlot(void* object, std::size_t slot, std::int32_t value) {
    std::memcpy(static_cast<unsigned char*>(object) + 0x28 + slot * 4, &value, sizeof(value));
}

void AddFloat(ck2net::content::DeclaredField* fields, int& count, const char* script,
              float value) {
    std::int32_t bits = 0;
    std::memcpy(&bits, &value, sizeof(bits));
    fields[count].field = script;
    fields[count].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Float);
    fields[count].integer = bits;
    ++count;
}

}  // namespace

void RunModifierBlockTests(HMODULE module) {
    using namespace ck2net;
    using namespace ck2net::content;
    std::printf("\n[modifier block: modify-existing values written for every block kind]\n");

    auto declareContent = reinterpret_cast<int (*)(const char*, const char*, const char*, int,
                                                    int, const DeclaredField*, int)>(
        GetProcAddress(module, "Ck2NetTest_DeclareContent"));
    auto registerBuilding = reinterpret_cast<int (*)(const char*, const char*, int,
                                                     const DeclaredField*, int, void*, void*,
                                                     void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterBuilding"));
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
    auto setContentKinds = reinterpret_cast<int (*)(const Ck2NetKindDesc* const*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetContentKinds"));
    auto eventObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_EventModifierObject"));
    auto buildingObject = reinterpret_cast<void* (*)(const char*)>(
        GetProcAddress(module, "Ck2NetTest_BuildingObject"));
    Check(declareContent != nullptr && registerBuilding != nullptr && applyContent != nullptr &&
              resetApplied != nullptr && clearPending != nullptr &&
              setContentRegistry != nullptr && setContentRva != nullptr &&
              setContentKinds != nullptr && eventObject != nullptr &&
              buildingObject != nullptr,
          "the modifier-block seams are exported");
    if (declareContent == nullptr || registerBuilding == nullptr || applyContent == nullptr ||
        resetApplied == nullptr || clearPending == nullptr || setContentRegistry == nullptr ||
        setContentRva == nullptr || setContentKinds == nullptr || eventObject == nullptr ||
        buildingObject == nullptr)
        return;

    auto drain = [&]() {
        clearPending();
        resetApplied();
    };
    auto seedEventModifier = [&](unsigned char* object, const char* name) {
        std::string storage(name);
        StandInEventModifierDefinitionCtor(object, &storage, 0);
        void* manager = *static_cast<void**>(EventModifierStandInSlot());
        StandInEventModifierDefinitionInsert(manager, object);
    };

    // 1. event_modifier: an existing object keeps its unsupplied slots and gains the declared one.
    {
        ResetEventModifierStandIn();
        setContentRegistry(EventModifierStandInSlot());
        drain();
        alignas(16) unsigned char existing[0x420] = {};
        seedEventModifier(existing, "old_event_mod");
        WriteSlot(existing, 42, 4242);
        WriteSlot(existing, 85, 0);
        existing[0x391] = 1;
        const int insertsAfterSeed = EventModifierStandInInserts();

        DeclaredField fields[2] = {};
        int count = 0;
        fields[count].field = "martial";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::Float);
        float martial = 1.5f;
        std::int32_t bits = 0;
        std::memcpy(&bits, &martial, sizeof(bits));
        fields[count].integer = bits;
        ++count;
        Check(declareContent("event_modifier", "testmod", "old_event_mod", 0, 0, fields,
                             count) == 1,
              "block modify: an existing event_modifier with martial records");
        applyContent();
        Check(ReadSlot(existing, 85) == 1500,
              "block modify: event_modifier martial lands in slot 85 as 1500");
        Check(ReadSlot(existing, 42) == 4242,
              "block modify: event_modifier leaves the unsupplied slot 42 untouched");
        Check(existing[0x391] == 0,
              "block modify: event_modifier clears the has-value byte +0x391 beside the store");
        Check(EventModifierStandInInserts() == insertsAfterSeed &&
                  eventObject("old_event_mod") == existing,
              "block modify: the parsed event_modifier is the object written, nothing inserted");

        // Construct path still writes the block once, through ContentConstruct only.
        drain();
        const std::size_t logMark = g_pluginLog.size();
        DeclaredField fresh[1] = {};
        int freshCount = 0;
        AddFloat(fresh, freshCount, "martial", 2.0f);
        Check(declareContent("event_modifier", "testmod", "fresh_mod", 0, 0, fresh,
                             freshCount) == 1,
              "block construct: a new event_modifier with martial records");
        applyContent();
        void* built = eventObject("fresh_mod");
        Check(built != nullptr && ReadSlot(built, 85) == 2000 &&
                  static_cast<unsigned char*>(built)[0x391] == 0,
              "block construct: the new event_modifier writes martial once at slot 85");
        int blockLines = 0;
        for (std::size_t index = logMark; index < g_pluginLog.size(); ++index) {
            if (g_pluginLog[index].find("event_modifier 'fresh_mod' (mod 'testmod'): martial "
                                        "written into the embedded modifier block") !=
                std::string::npos)
                ++blockLines;
        }
        Check(blockLines == 1,
              "block construct: the block writer runs exactly once, not double-applied");

        drain();
        setContentRegistry(nullptr);
        ResetEventModifierStandIn();
    }

    // 2. building: the parsed building gains the block slot, unsupplied slots stay.
    {
        drain();
        void* savedLast = g_lastBuildingObject;
        const std::size_t savedNames = g_buildingNames.size();
        const int savedConstructs = g_buildingConstructs;
        const int savedPrepares = g_buildingPrepares;
        const int savedFinalises = g_buildingFinalises;
        setContentRegistry(BuildingRegistrySlot());

        alignas(16) unsigned char existing[0x7a8] = {};
        std::string storage("old_building_x");
        StandInBuildingCtor(existing, &storage, 7, 1);
        WriteSlot(existing, 42, 4242);
        WriteSlot(existing, 85, 0);
        existing[0x391] = 1;
        const int constructsAfterSeed = g_buildingConstructs;

        DeclaredField fields[2] = {};
        int count = 0;
        fields[count].field = "holding_type";
        fields[count].type = static_cast<std::uint32_t>(Ck2NetValueType::Enum);
        fields[count].integer = 1;
        ++count;
        AddFloat(fields, count, "martial", 1.5f);
        Check(registerBuilding("testmod", "old_building_x", 100, fields, count, nullptr,
                               nullptr, nullptr, nullptr) == 1,
              "block modify: an existing building with martial records");
        applyContent();
        Check(ReadSlot(existing, 85) == 1500,
              "block modify: building martial lands in slot 85 as 1500");
        Check(ReadSlot(existing, 42) == 4242,
              "block modify: building leaves the unsupplied slot 42 untouched");
        Check(existing[0x391] == 0,
              "block modify: building clears the has-value byte +0x391");
        Check(g_buildingConstructs == constructsAfterSeed && buildingObject("old_building_x") ==
                  existing,
              "block modify: the parsed building is written, nothing constructed or inserted");
        Check(g_buildingPrepares == savedPrepares && g_buildingFinalises == savedFinalises,
              "block modify: the parsed building is not prepared or finalised");

        drain();
        setContentRegistry(nullptr);
        g_buildingNames.resize(savedNames);
        g_lastBuildingObject = savedLast;
        g_buildingConstructs = savedConstructs;
        g_buildingPrepares = savedPrepares;
        g_buildingFinalises = savedFinalises;
    }

    // 3. law: an existing law gains a Modifiers slot (castle_vassal_min_levy, slot 22).
    {
        ResetLawStandIn();
        setContentRegistry(LawManagerSlot());
        setContentRva(0x1665e70u, LawDefaultGroupCell());
        drain();
        const int savedDecisionCtors = g_decisionCtors;
        void* existing = SeedLawStandIn("old_law_block", 0);
        auto* bytes = static_cast<unsigned char*>(existing);
        WriteSlot(existing, 42, 4242);
        WriteSlot(existing, 22, 0);
        WriteSlot(existing, 85, 0);
        bytes[0x391] = 1;

        DeclaredField fields[1] = {};
        int count = 0;
        AddFloat(fields, count, "castle_vassal_min_levy", 0.02f);
        Check(declareContent("law", "testmod", "old_law_block", 0, 0, fields, count) == 1,
              "block modify: an existing law with castle_vassal_min_levy records");
        applyContent();
        Check(ReadSlot(existing, 22) == 20,
              "block modify: law castle_vassal_min_levy lands in slot 22 as 20");
        Check(ReadSlot(existing, 42) == 4242 && ReadSlot(existing, 85) == 0,
              "block modify: law leaves the unsupplied slots 42 and 85 untouched");
        Check(bytes[0x391] == 0,
              "block modify: law clears the has-value byte +0x391");
        Check(PluginLogged("law 'old_law_block' (mod 'testmod'): castle_vassal_min_levy "
                           "written into the embedded modifier block"),
              "block modify: the law block write is logged with the slot");

        drain();
        setContentRegistry(nullptr);
        ResetLawStandIn();
        g_decisionCtors = savedDecisionCtors;
    }

    // 4. trait: "trait" is a modifier-block kind in the plugin table, though this build has no
    // generated trait descriptor yet. A synthetic trait descriptor over the event-modifier
    // stand-in drives the plugin's trait entry through the modify-existing path.
    {
        ResetEventModifierStandIn();
        setContentRegistry(EventModifierStandInSlot());
        drain();
        alignas(16) unsigned char existing[0x420] = {};
        seedEventModifier(existing, "old_trait_like");
        WriteSlot(existing, 42, 4242);
        WriteSlot(existing, 85, 0);
        existing[0x391] = 1;

        Ck2NetKindDesc traitKind = event_modifier::kKind;
        traitKind.kind = "trait";
        const Ck2NetKindDesc* kinds[1] = {&traitKind};
        DeclaredField traitFields[1] = {};
        int count = 0;
        AddFloat(traitFields, count, "martial", 1.5f);
        Check(setContentKinds(kinds, 1) == 1 &&
                  declareContent("trait", "testmod", "old_trait_like", 0, 0, traitFields,
                                 count) == 1,
              "block modify: a trait declaration carrying only martial records");
        applyContent();
        Check(ReadSlot(existing, 85) == 1500,
              "block modify: trait martial lands in slot 85 as 1500");
        Check(ReadSlot(existing, 42) == 4242,
              "block modify: trait leaves the unsupplied slot 42 untouched");
        Check(existing[0x391] == 0,
              "block modify: trait clears the has-value byte +0x391");
        Check(PluginLogged("trait 'old_trait_like' (mod 'testmod'): martial written into the "
                           "embedded modifier block"),
              "block modify: the trait block write is logged");

        drain();
        setContentKinds(nullptr, 0);
        setContentRegistry(nullptr);
        ResetEventModifierStandIn();
    }
}

}  // namespace ck2net_test
