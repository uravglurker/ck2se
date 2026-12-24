// The base-member interpreter fixture and the shipped table.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void ReportBaseCheck(const char* what, int ok) { Check(ok != 0, what); }

void RunBaseWiringTests(HMODULE module, bool (*load)(const Ck2seInterface*)) {
    std::printf("\n[base members: the interpreter fixture, then the shipped table]\n");

    std::printf("[base fixture: the interpreter, four op shapes, the malformed rows]\n");
    const int baseFixtureFailures = ck2net::RunBaseFixtureCheck(&ReportBaseCheck);
    Check(baseFixtureFailures == 0, "the interpreter fixture passed every check");

    auto rowCount = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_BaseRowCount"));
    auto wiredCount =
        reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_BaseWiredCount"));
    auto rowName =
        reinterpret_cast<const char* (*)(int)>(GetProcAddress(module, "Ck2NetTest_BaseRowName"));
    auto rowWired =
        reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_BaseRowWired"));
    using BaseReadFn = int (*)(void*, int, int, int, long long*);
    using BaseWriteFn = int (*)(void*, int, int, int, long long);
    auto read = reinterpret_cast<BaseReadFn>(GetProcAddress(module, "Ck2NetTest_BaseRead"));
    auto write = reinterpret_cast<BaseWriteFn>(GetProcAddress(module, "Ck2NetTest_BaseWrite"));
    Check(rowCount != nullptr && wiredCount != nullptr && rowName != nullptr &&
              rowWired != nullptr && read != nullptr && write != nullptr,
          "the base seams are exported");
    if (rowCount == nullptr || wiredCount == nullptr || rowName == nullptr ||
        rowWired == nullptr || read == nullptr || write == nullptr)
        return;

    auto rowEntity =
        reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_BaseRowEntity"));
    auto rowWitness =
        reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_BaseRowWitness"));
    auto memberCount =
        reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_BaseMemberCount"));
    Check(rowEntity != nullptr && rowWitness != nullptr && memberCount != nullptr,
          "the base row attribute seams are exported");
    if (rowEntity == nullptr || rowWitness == nullptr || memberCount == nullptr) return;

    Check(memberCount() == rowCount() && rowCount() > 0,
          "the load bound every generated Base row, not an empty table");
    Check(wiredCount() >= 1 && PluginLogged("generated rows wired"),
          "the load wires the rows whose witnesses resolve and says how many");

    int ageRow = -1;
    for (int index = 0; index < rowCount(); ++index) {
        const char* name = rowName(index);
        if (name != nullptr && std::strcmp(name, "Character.Age") == 0) {
            ageRow = index;
            break;
        }
    }
    Check(ageRow >= 0 && rowWired(ageRow) == 1,
          "Character.Age is a wired row of the generated table");
    if (ageRow < 0) return;

    FillLiveCharacter();
    void* character = g_character;
    long long value = -1;
    const int ageEntity = rowEntity(ageRow);
    const int ageWitness = rowWitness(ageRow);
    Check(read(character, ageEntity, ageRow, ageWitness, &value) == 1 && value == 42,
          "BaseRead answers the generated Character.Age row a real value (42)");
    Check(ageWitness == ck2net::kFixtureAgeWitness,
          "the generated row's witness is the age body the manifest proves");

    int prestigeRow = -1;
    for (int index = 0; index < rowCount(); ++index) {
        const char* name = rowName(index);
        if (name != nullptr && std::strcmp(name, "Character.PrestigeMilli") == 0) {
            prestigeRow = index;
            break;
        }
    }
    Check(prestigeRow >= 0 && rowWired(prestigeRow) == 1,
          "Character.PrestigeMilli is a wired row of the generated table");
    if (prestigeRow >= 0) {
        const int prestigeEntity = rowEntity(prestigeRow);
        const int prestigeWitness = rowWitness(prestigeRow);
        Check(read(character, prestigeEntity, prestigeRow, prestigeWitness, &value) == 1 &&
                  value == 1500,
              "BaseRead walks +0x28 -> +0x1a4 two steps for the generated PrestigeMilli row (1500)");
    }

    int plotRow = -1;
    for (int index = 0; index < rowCount(); ++index) {
        const char* name = rowName(index);
        if (name != nullptr && std::strcmp(name, "Character.ActivatePlot") == 0) {
            plotRow = index;
            break;
        }
    }
    Check(plotRow >= 0 && rowWired(plotRow) == 1,
          "Character.ActivatePlot is a raw-write row of the generated table (PietyMilli and PrestigeMilli are the others)");
    if (plotRow >= 0) {
        alignas(16) unsigned char plotTail[0x240] = {};
        Place(g_record, 0x128, static_cast<void*>(plotTail));
        const int plotEntity = rowEntity(plotRow);
        const int plotWitness = rowWitness(plotRow);
        Check(write(character, plotEntity, plotRow, plotWitness, 7) == 1 &&
                  Placed<std::uint8_t>(plotTail, 0x228) == 7,
              "BaseWrite stores a byte through the generated ActivatePlot row's path");
        Check(read(character, plotEntity, plotRow, plotWitness, &value) == 1 && value == 7,
              "the stored byte reads back through the generated row");
    }

    value = 77;
    Check(read(character, ageEntity, ageRow, ageWitness + 1, &value) == -1 && value == 0,
          "a witness mismatch answers -1 and leaves the scalar cleared");
    Check(read(character, ageEntity + 1, ageRow, ageWitness, &value) == -1,
          "an entity mismatch answers -1");
    Check(read(nullptr, ageEntity, ageRow, ageWitness, &value) == 0,
          "a null object is the empty answer, 0");
    Check(read(reinterpret_cast<void*>(static_cast<std::uintptr_t>(16)), ageEntity, ageRow,
               ageWitness, &value) == -2,
          "an unreadable object is -2, never a default read");

    Check(write(character, ageEntity, ageRow, 0, 9) == -1,
          "the generated row's write-none setter refuses the store");
    Check(PluginLogged("set refused: write-none"), "the refusal names write-none");

    (void)load;
}


void RunManifestTests(HMODULE module) {
    std::printf("\n[ck2al manifest: every hardcoded id maps to the symbol it claims]\n");

    auto idCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_EngineIdCount"));
    auto idName = reinterpret_cast<const char* (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EngineIdName"));
    auto idValue = reinterpret_cast<unsigned long long (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_EngineId"));
    Check(idCount != nullptr && idName != nullptr && idValue != nullptr,
          "the engine id seam is exported");
    if (idCount == nullptr || idName == nullptr || idValue == nullptr) return;

    struct Expected {
        const char* name;
        std::uintptr_t address;
    };
    const Expected expected[] = {
        {"clause creator", 0x140ACB4A0},
        {"effect factory", 0x140544C50},
        {"children push_back", 0x1400B21E0},
        {"game pump", 0x140CF99A0},
        {"trigger ctor", 0x140ACD980},
        {"trigger vtable", 0x1410B89F0},
        {"effect ctor", 0x140544A10},
        {"effect vtable", 0x14103E330},
        {"trigger base dtor", 0x140AB6430},
        {"effect base dtor", 0x140544AF0},
        {"trigger value dtor", 0x1406DB210},
        {"std::string::assign", 0x1400B1240},
        {"console execute", 0x1403F1050},
        {"age witness", 0x140B1C040},
        {"base fixture age witness", 0x140B1C040},
        {"base fixture prestige witness", 0x140B0F8A0},
        {"wealth trigger witness", 0x140B132B0},
        {"wealth effect witness", 0x14055E6A0},
        {"piety trigger witness", 0x140B0FCF0},
        {"prestige trigger witness", 0x140B0F8A0},
        {"landed trigger witness", 0x140B1D1A0},
        {"has_trait trigger witness", 0x140B0E450},
        {"add_trait effect witness", 0x14059D810},
        {"id lookup witness", 0x140232600},
        {"num_of_titles witness", 0x140B36E80},
        {"any_vassal witness", 0x140AEA7E0},
        {"any_child witness", 0x140B210E0},
        {"any_courtier witness", 0x140AF68B0},
        {"any_sibling witness", 0x140B22820},
        {"any_dynasty_member witness", 0x140AE8FD0},
        {"any_realm_character witness", 0x140AE88F0},
        {"any_courtier_or_vassal witness", 0x140AF6FB0},
        {"married trigger witness", 0x140B1E770},
        {"same_sex trigger witness", 0x140B49B40},
        {"is_opposite_sex trigger witness", 0x140B4C270},
        {"primary title", 0x140200870},
        {"named resolver", 0x1406E9390},
        {"trait insert", 0x1401E8E50},
        {"trait erase", 0x1401E93B0},
        {"add wealth", 0x14024BAA0},
        {"opinion", 0x1404124C0},
        {"opinion add", 0x140257E90},
        {"add months", 0x1401ACC30},
        {"add friend", 0x14024A020},
        {"add rival", 0x14024A3D0},
        {"add lover", 0x1401FB480},
        {"is_friend pair test", 0x140249F70},
        {"is_rival pair test", 0x14024A320},
        {"location body", 0x1402026F0},
        {"current date", 0x140780A60},
        {"is_powerful_vassal body", 0x140421BD0},
        {"family-palace nav body", 0x1400B2CC0},
        {"relation-kind body", 0x1402099B0},
        {"betroth writer", 0x1401FACB0},
        {"divorce pre-step", 0x14020F540},
        {"character plot", 0x1400EBE30},
        {"reveal plot", 0x140372190},
        {"nickname writer", 0x1401BD640},
        {"province modifier add", 0x140927FD0},
        {"province modifier remove", 0x140927BD0},
        {"variable store resolver", 0x1405A13E0},
        {"variable store find", 0x140462070},
        {"variable store set", 0x140BD6690},
        {"flag probe wrapper", 0x140701770},
        {"flag probe witness", 0x140701980},
        {"flag intern", 0x1407016E0},
        {"flag set", 0x140700D00},
        {"flag clear", 0x140700E70},
        {"decision ctor", 0x140464340},
        {"decision vtable", 0x14102C7D8},
        {"decision map insert", 0x14017C680},
        {"decision vector push", 0x1400CEFF0},
        {"decision manager getter", 0x14046AB90},
        {"decision target filter map", 0x140469990},
        {"decision description tooltip builder", 0x1404654C0},
        {"decision effect tooltip builder", 0x140465890},
        {"decision modifier list builder", 0x14086DF90},
        {"decision tooltip localisation lookup", 0x1406996A0},
        {"engine allocator", 0x140DC423C},
        {"engine free", 0x140DC4520},
        {"token table probe", 0x1401849A0},
        {"token name map", 0x14165CBC8},
        {"event manager getter", 0x1406CC120},
        {"event ctor", 0x1406C6610},
        {"event vtable", 0x141062080},
        {"event id lookup", 0x1406CF1B0},
        {"event fire path", 0x1406CE130},
        {"delayed event queue", 0x14025F090},
        {"event namespace find", 0x1406CFB10},
        {"event namespace insert", 0x1406CFA70},
        {"event option ctor", 0x1406C5140},
        {"event option vtable", 0x141062050},
        {"option text ctor", 0x1406D0980},
        {"option text vtable", 0x141062468},
        {"title/description picker ctor", 0x1406C53D0},
        {"title/description picker vtable", 0x141062020},
        {"scope resolver", 0x1406DB5B0},
        {"scope context clone", 0x1406D5510},
        {"scope context destructor", 0x1406D3BC0},
        {"scope character setter", 0x1400EBA10},
        {"scope context vtable", 0x140FF6C78},
        {"event target save arm", 0x1406D58B0},
        {"tier 2 trigger text vtable", 0x1410ABF00},
        {"tier 2 effect text vtable", 0x141047498},
        {"clause base ctor", 0x140AB6390},
        {"trigger parse entry", 0x140ACECB0},
        {"effect parse entry", 0x140557830},
        {"tier 2 name array", 0x141667590},
        {"tier 2 max token id", 0x141667588},
        {"scripted trigger table", 0x1409E3E10},
        {"scripted trigger find", 0x1409E4930},
        {"scripted trigger vtable", 0x141089A18},
        {"scripted trigger evaluate", 0x140ACC080},
        {"scripted effect table", 0x1409E17D0},
        {"scripted effect find", 0x1409E22A0},
        {"scripted effect vtable", 0x141089768},
        {"scripted effect execute", 0x1405546D0},
        {"scripted tech count", 0x140A37070},
        {"scripted tech record", 0x140A37480},
        {"scripted name equals", 0x1400B2750},
        {"scripted trait find", 0x140AAAF50},
        {"scripted trait registry", 0x141667540},
        {"content string list grow", 0x14016A170},
        {"content append window", 0x140387290},
        {"minor title finder", 0x140A87680},
        {"minor title ctor", 0x140A7A340},
        {"minor title insert", 0x140A874E0},
        {"minor title grant", 0x1401E9FF0},
        {"minor title revoke", 0x1401EAAB0},
        {"opinion modifier ctor", 0x1408B0CB0},
        {"opinion modifier insert", 0x1401AC860},
        {"content name hash find", 0x1401AC900},
        {"event modifier ctor", 0x1408700E0},
        {"event modifier insert", 0x140874C60},
        {"learning trigger witness", 0x140B0CBA0},
        {"martial trigger witness", 0x140B0B0E0},
        {"diplomacy trigger witness", 0x140B0B9D0},
        {"stewardship trigger witness", 0x140B0C2B0},
        {"intrigue trigger witness", 0x140B0D490},
        {"tier trigger witness", 0x140B2D550},
        {"has_law trigger witness", 0x140B32DE0},
        {"law map find", 0x14017C760},
        {"religion registry", 0x140990F20},
        {"religion find", 0x1409A6760},
        {"religion group find", 0x140992720},
        {"religion-of-kind accessor", 0x1401F8E40},
        {"religion trigger witness", 0x140ADF290},
        {"religion_group trigger witness", 0x140ADF930},
        {"religion ordinal reader", 0x1406E8990},
        {"religion loader", 0x140991880},
        {"culture registry", 0x14045BB80},
        {"culture find", 0x140461F80},
        {"culture trigger witness", 0x140ADDD20},
        {"culture ctor witness", 0x14045DD90},
        {"province culture getter", 0x140930E70},
        {"province religion getter", 0x140931360},
        {"character set culture", 0x1401FA4A0},
        {"character set religion", 0x1401F90F0},
        {"realm culture refresh", 0x1404A53C0},
        {"abdicate effect body", 0x1405B07A0},
        {"banish effect body", 0x140592660},
        {"empty title cell", ManifestAddressNamed("empty_title_cell")},
        {"title pool cell", ManifestAddressNamed("title_pool")},
        {"world pointer cell", ManifestAddressNamed("world_pointer")},
        {"session idler cell", ManifestAddressNamed("game_session_idler")},
        {"context field 58 cell", ManifestAddressNamed("context_field_58_cell")},
        {"context field 20 cell", ManifestAddressNamed("context_field_20_cell")},
        {"context field a0 cell", ManifestAddressNamed("context_field_a0_cell")},
        {"null character cell", ManifestAddressNamed("null_character_cell")},
        {"context field 28 cell", ManifestAddressNamed("context_field_28_cell")},
        {"title record class", 0x141089CF0},
        {"title CTitle class", 0x14108FA18},
        {"ai body", 0x140B26090},
    };
    const int expectedCount = static_cast<int>(sizeof(expected) / sizeof(expected[0]));

    char seamRow[96];
    std::snprintf(seamRow, sizeof(seamRow),
                  "the seam lists every id the plugin hardcodes (%d)", expectedCount);
    Check(idCount() == expectedCount, seamRow);
    if (idCount() != expectedCount) {
        std::printf("  (seam has %d, this test knows %d)\n", idCount(), expectedCount);
    }

    for (const Expected& row : expected) {
        int index = -1;
        for (int i = 0; i < idCount(); ++i) {
            if (idName(i) != nullptr && std::strcmp(idName(i), row.name) == 0) {
                index = i;
                break;
            }
        }
        char what[256];
        std::snprintf(what, sizeof(what), "'%s' is in the id seam", row.name);
        Check(index >= 0, what);
        if (index < 0) continue;

        const std::uint64_t id = idValue(index);
        const std::uintptr_t address = ManifestAddress(id);
        std::snprintf(what, sizeof(what), "%s: id %llu -> 0x%llx (manifest)", row.name,
                      static_cast<unsigned long long>(id),
                      static_cast<unsigned long long>(address));
        Check(address == row.address, what);
    }
}

}  // namespace ck2net_test
