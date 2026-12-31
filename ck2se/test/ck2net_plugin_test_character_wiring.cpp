// The shipped character table, accessor by accessor.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

int g_inCommandArmCalls = 0;
unsigned char g_inCommandArmAnswer = 0;
unsigned char __cdecl InCommandArm(void*) {
    ++g_inCommandArmCalls;
    return g_inCommandArmAnswer;
}
alignas(16) unsigned char g_inCommandArmObject[0x10];
void* g_inCommandArmVtable[16];
alignas(8) void* g_artifactCellStorage = nullptr;

}  // namespace

void RunCharacterWiringTests(HMODULE module, bool (*load)(const Ck2seInterface*)) {
    std::printf("\n[character wiring: the shipped table, and a missing id]\n");

    auto wired = reinterpret_cast<int (*)(int)>(GetProcAddress(module, "Ck2NetTest_CharacterWired"));
    auto invoke = reinterpret_cast<int (*)(int, void*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_Invoke"));
    Check(wired != nullptr && invoke != nullptr, "the character seams are exported");
    if (wired == nullptr || invoke == nullptr) return;

    const int implemented[] = {ck2net::kSlotGetId,     ck2net::kSlotIsValid,
                               ck2net::kSlotAge,       ck2net::kSlotPiety,
                               ck2net::kSlotWealth,    ck2net::kSlotPrestige,
                               ck2net::kSlotLanded,    ck2net::kSlotInCommand,
                               ck2net::kSlotHasTrait,
                               ck2net::kSlotAddTrait,  ck2net::kSlotSetWealth,
                               ck2net::kSlotHasVariable, ck2net::kSlotGetVariable,
                               ck2net::kSlotAddVariable, ck2net::kSlotSetVariable,
                               ck2net::kSlotHasFlag, ck2net::kSlotSetFlag,
                               ck2net::kSlotClearFlag, ck2net::kSlotHasGlobalFlag,
                               ck2net::kSlotSetGlobalFlag, ck2net::kSlotClearGlobalFlag,
                               ck2net::kSlotFlagDaysLeft, ck2net::kSlotSetTimedFlag,
                               ck2net::kSlotReduceFlagDays, ck2net::kSlotExtendFlagDays,
                               ck2net::kSlotHasArtifact, ck2net::kSlotAddArtifact,
                               ck2net::kSlotDestroyArtifact, ck2net::kSlotArtifactSet,
                               ck2net::kSlotTier, ck2net::kSlotHasLaw,
                               ck2net::kSlotTraitSet, ck2net::kSlotRemoveTrait,
                               ck2net::kSlotTraitNamed, ck2net::kSlotHasTraitId,
                               ck2net::kSlotReligionId, ck2net::kSlotOpinion,
                               ck2net::kSlotMarried, ck2net::kSlotSameSex,
                               ck2net::kSlotOppositeSex, ck2net::kSlotAi,
                               ck2net::kSlotHasHeresies, ck2net::kSlotHasDlc,
                               ck2net::kSlotHasGameRule, ck2net::kSlotIsFriend,
                               ck2net::kSlotIsRival, ck2net::kSlotIsSibling,
                               ck2net::kSlotIsLiegeOrAbove, ck2net::kSlotIsAtLocation,
                               ck2net::kSlotIsAlive, ck2net::kSlotIsPowerfulVassal,
                               ck2net::kSlotLocationProvince, ck2net::kSlotIsLover,
                               ck2net::kSlotIsFemale, ck2net::kSlotIsPatrician,
                               ck2net::kSlotIsHeretic, ck2net::kSlotIsCloseRelative,
                               ck2net::kSlotIsMotherOf, ck2net::kSlotHasMinorTitle,
                               ck2net::kSlotHasJobTitle, ck2net::kSlotHasPlot,
                               ck2net::kSlotNumOfCountTitles, ck2net::kSlotPrisoner,
                               ck2net::kSlotAddFertility,
                               ck2net::kSlotAddMilitaryTechPoints,
                               ck2net::kSlotAddEconomyTechPoints,
                               ck2net::kSlotAddCultureTechPoints,
                               ck2net::kSlotDeath, ck2net::kSlotGiveNickname,
                               ck2net::kSlotAddProvinceModifier,
                               ck2net::kSlotRemoveProvinceModifier,
                               ck2net::kSlotCreateCharacter,
                               ck2net::kSlotSocietyMemberOf, ck2net::kSlotSocietyRank,
                               ck2net::kSlotSocietyRankIs,
                               ck2net::kSlotProvinceCulture, ck2net::kSlotProvinceReligion,
                               ck2net::kSlotSetCulture, ck2net::kSlotSetReligion,
                               ck2net::kSlotAbdicate, ck2net::kSlotBanish};
    auto setMinorTitleDatabase = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetMinorTitleDatabase"));
    Check(setMinorTitleDatabase != nullptr, "the title-database seam is exported");
    auto setArtifactCells = reinterpret_cast<void (*)(void*, void*, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetArtifactCells"));
    Check(setArtifactCells != nullptr, "the artifact cell seam is exported");
    if (setMinorTitleDatabase != nullptr) {
        setMinorTitleDatabase(MinorTitleStandInSlot());
        if (setArtifactCells != nullptr) {
            setArtifactCells(&g_artifactCellStorage, &g_artifactCellStorage,
                             &g_artifactCellStorage, &g_artifactCellStorage);
        }
        Check(load(&g_interface), "with the stand-in title database the plugin loads again");
    }
    for (int slot : implemented) {
        char what[128];
        std::snprintf(what, sizeof(what), "table entry %d is wired to a proven offset", slot);
        Check(wired(slot) == 1, what);
    }
    Check(PluginLogged("character accessors: 81 of 92 wired to a proven offset"),
          "the load logs how many Character accessors it wired");

    FillLiveCharacter();
    void* character = g_character;
    Check(invoke(ck2net::kSlotAge, character, nullptr, 0) == 42,
          "the shipped table's GetAge reads the stand-in's +0x1ca");
    Check(invoke(ck2net::kSlotGetId, character, nullptr, 0) == 4242,
          "the shipped table's GetId reads the stand-in's +0x14");
    Check(invoke(ck2net::kSlotIsValid, character, nullptr, 0) == 1,
          "the shipped table's IsValid reads the stand-in's +0x1e9");
    Check(invoke(ck2net::kSlotWealth, character, nullptr, 0) == 100 * ck2net::kWealthUnit,
          "the shipped table's GetWealth reads the stand-in's raw Q15 record");
    Check(invoke(ck2net::kSlotHasTrait, character, "brave", 0) == 1,
          "the shipped table's HasTrait resolves the name and scans the set");
    Check(invoke(ck2net::kSlotAi, character, nullptr, 0) == 1,
          "the shipped table's IsAi reads the stand-in's record flags byte");

    {
        auto characterName = reinterpret_cast<int (*)(void*, char*, int)>(
            GetProcAddress(module, "Ck2NetTest_CharacterName"));
        Check(characterName != nullptr, "the CharacterName seam is exported");
        if (characterName != nullptr) {
            alignas(16) unsigned char fixture[0x1F0] = {};
            char name[64] = "x";
            Check(characterName(nullptr, name, sizeof(name)) == 0 && name[0] == '\0',
                  "an empty handle answers the empty string, not a refusal");
            Check(characterName(nullptr, nullptr, 0) == -1,
                  "a null buffer or zero capacity is refused");
            WriteStandInStringAt(fixture, ck2net::kCharacterNameOffset, "John");
            Check(characterName(fixture, name, sizeof(name)) == 4 &&
                      std::strcmp(name, "John") == 0,
                  "the name std::string at +0x38 reads as UTF-8 (John)");
            WriteStandInStringAt(fixture, ck2net::kCharacterNameOffset,
                                 "Mopsouest\xed" "a");
            Check(characterName(fixture, name, sizeof(name)) == 12 &&
                      std::strcmp(name, "Mopsouest\xc3\xad" "a") == 0,
                  "a Windows-1252 byte decodes to UTF-8 (0xed -> i-acute)");
            char small[11] = {};
            Check(characterName(fixture, small, sizeof(small)) == 9 &&
                      std::strcmp(small, "Mopsouest") == 0,
                  "a short buffer cuts at a character boundary");
            WriteStandInStringAt(fixture, ck2net::kCharacterNameOffset, "J\xfclich");
            Check(characterName(fixture, name, sizeof(name)) == 7 &&
                      std::strcmp(name, "J\xc3\xbclich") == 0,
                  "0xfc decodes to u-umlaut");
            const char* longName = "A long character name over sixteen bytes";
            WriteStandInStringAt(fixture, ck2net::kCharacterNameOffset, longName);
            const int longLength = static_cast<int>(std::strlen(longName));
            Check(characterName(fixture, name, sizeof(name)) == longLength &&
                      std::strcmp(name, longName) == 0,
                  "a heap-backed name over the inline capacity is read");
            name[0] = 'x';
            WriteStandInStringAt(fixture, ck2net::kCharacterNameOffset, "");
            Check(characterName(fixture, name, sizeof(name)) == 0 && name[0] == '\0',
                  "a stored empty name is the empty string");
            name[0] = 'x';
            WriteStandInStringAt(fixture, ck2net::kCharacterNameOffset, "bad\x81" "name");
            Check(characterName(fixture, name, sizeof(name)) == -1 && name[0] == '\0',
                  "a byte Windows-1252 leaves undefined is refused, not substituted");
        }
    }

    FillHeresyFixtures();
    Place(g_character, ck2net::kCharacterReligionOffset,
          static_cast<void*>(g_religionCatholic));
    Check(invoke(ck2net::kSlotHasHeresies, character, nullptr, 0) == 1,
          "the shipped table's HasHeresies finds sunni under catholic");
    g_dlcPresentAnswer = 1;
    Check(invoke(ck2net::kSlotHasDlc, character, "Sons of Abraham", 0) == 1,
          "the shipped table's HasDlc asks the game's DLC list");
    g_gameRuleSelectedAnswer = 405;
    auto hasGameRule = reinterpret_cast<int (*)(void*, const char*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_HasGameRule"));
    Check(hasGameRule != nullptr, "the HasGameRule seam is exported");
    if (hasGameRule != nullptr) {
        Check(hasGameRule(character, "childhood_event_targets", "realm") == 1,
              "the shipped table's HasGameRule matches the selected option id");
    }

    g_resolveNamedCalls = 0;
    const int tableBraveId = invoke(ck2net::kSlotTraitNamed, nullptr, "brave", 0);
    Check(tableBraveId == 7 && g_resolveNamedCalls == 1,
          "the shipped table's TraitNamed resolves the name once and answers the id");
    g_resolveNamedCalls = 0;
    const int heldById = invoke(ck2net::kSlotHasTraitId, character, nullptr, tableBraveId);
    const int heldAgain = invoke(ck2net::kSlotHasTraitId, character, nullptr, tableBraveId);
    Check(heldById == 1 && heldAgain == 1 && g_resolveNamedCalls == 0,
          "two HasTrait calls with the resolved handle do no engine name lookup");
    Check(invoke(ck2net::kSlotTraitNamed, nullptr, "not_a_trait", 0) == -1,
          "an unknown trait name through the shipped table answers no id");
    FillReligionFixtures();
    Check(invoke(ck2net::kSlotReligionId, static_cast<void*>(g_religionCatholic), nullptr, 0) == 4,
          "the shipped table's ReligionId reads the registry ordinal");
    invoke(ck2net::kSlotSetWealth, character, nullptr, 105);
    Check(invoke(ck2net::kSlotWealth, character, nullptr, 0) == 105 * ck2net::kWealthUnit,
          "the shipped table's SetWealth reaches the engine's mutation, which wrote the field");
    FillLiveCharacter();
    Check(invoke(ck2net::kSlotHasVariable, character, "orchard", 0) == 0,
          "the shipped table's HasVariable is false for a name the store never saw");
    invoke(ck2net::kSlotAddVariable, character, "orchard", 3);
    Check(invoke(ck2net::kSlotGetVariable, character, "orchard", 0) == 3,
          "the shipped table's AddVariable wrote the stand-in's store at record+0x28");
    invoke(ck2net::kSlotSetVariable, character, "orchard", 9);
    Check(invoke(ck2net::kSlotGetVariable, character, "orchard", 0) == 9 &&
              invoke(ck2net::kSlotHasVariable, character, "orchard", 0) == 1,
          "the shipped table's SetVariable replaced the value in place");
    Check(invoke(ck2net::kSlotGetVariable, character, "never_set", 0) == 0,
          "the shipped table's GetVariable answers 0 for an unset name");
    Check(invoke(ck2net::kSlotHasFlag, character, "orchard", 0) == 0,
          "the shipped table's HasFlag is false for a flag never set");
    invoke(ck2net::kSlotSetFlag, character, "orchard", 0);
    Check(invoke(ck2net::kSlotHasFlag, character, "orchard", 0) == 1,
          "the shipped table's SetFlag wrote the flag HasFlag then finds");
    invoke(ck2net::kSlotClearFlag, character, "orchard", 0);
    Check(invoke(ck2net::kSlotHasFlag, character, "orchard", 0) == 0,
          "the shipped table's ClearFlag removed it");
    // `in_command`: the engine's own read (0x1401AE040#L9-L18) over the stand-in record, both ways.
    FillLiveCharacter();
    g_inCommandArmCalls = 0;
    g_inCommandArmAnswer = 0;
    Place(g_record, ck2net::kRecordInCommandObjectOffset, nullptr);
    Place(g_record, ck2net::kRecordInCommandUnitOffset, nullptr);
    Check(invoke(ck2net::kSlotInCommand, character, nullptr, 0) == 0,
          "the shipped table's InCommand answers false for a character not in command");
    Place(g_record, ck2net::kRecordInCommandUnitOffset, static_cast<void*>(g_record));
    Check(invoke(ck2net::kSlotInCommand, character, nullptr, 0) == 1,
          "the record's +0xcf8 pointer makes the shipped table's InCommand true");
    Place(g_record, ck2net::kRecordInCommandUnitOffset, nullptr);
    Place(g_inCommandArmObject, 0, static_cast<void*>(g_inCommandArmVtable));
    Place(g_inCommandArmVtable, ck2net::kInCommandMethodOffset,
          static_cast<void*>(&InCommandArm));
    Place(g_record, ck2net::kRecordInCommandObjectOffset,
          static_cast<void*>(g_inCommandArmObject));
    g_inCommandArmAnswer = 1;
    Check(invoke(ck2net::kSlotInCommand, character, nullptr, 0) == 1 &&
              g_inCommandArmCalls == 1,
          "the +0xcf0 object's vtable slot 9 is the read's first half");
    g_inCommandArmAnswer = 0;
    Check(invoke(ck2net::kSlotInCommand, character, nullptr, 0) == 0 &&
              g_inCommandArmCalls == 2,
          "with both halves clear the shipped table's InCommand answers false");
    Place(g_record, ck2net::kRecordInCommandObjectOffset, nullptr);
    Check(invoke(ck2net::kSlotInCommand, nullptr, nullptr, 0) == 0,
          "an empty character answers InCommand false");
    // `society_member_of` and `society_rank`: the pool lookup plus the member list, over the
    // fixture's society object, and the block form distinguished from the plain read.
    FillLiveCharacter();
    Place(g_record, ck2net::kRecordSocietyIdOffset,
          static_cast<std::uint32_t>(kFixtureSocietyId));
    Check(invoke(ck2net::kSlotSocietyMemberOf, character, "military_knights", 0) == 1,
          "the shipped table's SocietyMemberOf answers true for the character's own society");
    Check(invoke(ck2net::kSlotSocietyMemberOf, character, "military_knights1", 0) == 0,
          "another society name answers false");
    Check(invoke(ck2net::kSlotSocietyMemberOf, character, "The Military Knights", 0) == 0,
          "the type's localised text at +0x318 is not the identity");
    Check(invoke(ck2net::kSlotSocietyRank, character, nullptr, 0) == 1,
          "the shipped table's SocietyRank reads the member element's +0x1c");
    Check(invoke(ck2net::kSlotSocietyRankIs, character, "military_knights", 1) == 1,
          "the block form answers true for the society and rank the character holds");
    Check(invoke(ck2net::kSlotSocietyRankIs, character, "military_knights", 2) == 0,
          "the block form answers false for another rank");
    Check(invoke(ck2net::kSlotSocietyRankIs, character, "military_knights1", 1) == 0,
          "the block form answers false for another society");
    Check(invoke(ck2net::kSlotSocietyMemberOf, nullptr, "military_knights", 0) == 0 &&
              invoke(ck2net::kSlotSocietyRank, nullptr, nullptr, 0) == -1 &&
              invoke(ck2net::kSlotSocietyRankIs, nullptr, "military_knights", 1) == 0,
          "an empty character answers false, -1 and false");
    Place(g_record, ck2net::kRecordSocietyIdOffset,
          static_cast<std::uint32_t>(ck2net::kNoSocietyId));
    Check(invoke(ck2net::kSlotSocietyMemberOf, character, "military_knights", 0) == 0 &&
              invoke(ck2net::kSlotSocietyRank, character, nullptr, 0) == -1 &&
              invoke(ck2net::kSlotSocietyRankIs, character, "military_knights", 1) == 0,
          "a character in no society answers false, -1 and false");

    // The province culture/religion reads and the two character-scope writers through the shipped
    // table: the getters read the world table's province, the writers reach the engine setters and
    // the read-back answers the written field.
    auto provinceCultureSeam = reinterpret_cast<int (*)(int, void**)>(
        GetProcAddress(module, "Ck2NetTest_ProvinceCulture"));
    auto provinceReligionSeam = reinterpret_cast<int (*)(int, int*, void**, void**)>(
        GetProcAddress(module, "Ck2NetTest_ProvinceReligion"));
    auto setCultureSeam = reinterpret_cast<int (*)(void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetCulture"));
    auto setReligionSeam = reinterpret_cast<int (*)(void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetReligion"));
    auto cultureOfSeam = reinterpret_cast<int (*)(void*, void**)>(
        GetProcAddress(module, "Ck2NetTest_CultureOf"));
    auto religionOfSeam = reinterpret_cast<int (*)(void*, int, int*, void**, void**)>(
        GetProcAddress(module, "Ck2NetTest_ReligionOf"));
    Check(provinceCultureSeam != nullptr && provinceReligionSeam != nullptr &&
              setCultureSeam != nullptr && setReligionSeam != nullptr &&
              cultureOfSeam != nullptr && religionOfSeam != nullptr,
          "the culture/religion read and write seams are exported");
    if (provinceCultureSeam != nullptr && provinceReligionSeam != nullptr &&
        setCultureSeam != nullptr && setReligionSeam != nullptr && cultureOfSeam != nullptr &&
        religionOfSeam != nullptr) {
        FillProvinceFixtures();
        FillCultureFixtures();
        FillReligionFixtures();
        FillLiveCharacter();
        Place(g_character, ck2net::kCharacterCultureOffset, static_cast<void*>(g_cultureGreek));
        Place(g_character, ck2net::kCharacterReligionOffset,
              static_cast<void*>(g_religionCatholic));

        void* cultureObject = nullptr;
        Check(invoke(ck2net::kSlotProvinceCulture, nullptr, nullptr, 1) == 1 &&
                  provinceCultureSeam(1, &cultureObject) == 1 &&
                  cultureObject == g_cultureGreek,
              "the shipped table's ProvinceCulture reads the world table's province getter");
        Check(invoke(ck2net::kSlotProvinceCulture, nullptr, nullptr, 3) == 0 &&
                  provinceCultureSeam(3, &cultureObject) == 0 && cultureObject == nullptr,
              "an empty province slot answers no culture through the table");
        int religionId = -1;
        void* religionObject = nullptr;
        void* religionGroup = nullptr;
        Check(invoke(ck2net::kSlotProvinceReligion, nullptr, nullptr, 1) == 1 &&
                  provinceReligionSeam(1, &religionId, &religionObject, &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == 4 &&
                  religionGroup == g_religionGroupChristian,
              "the shipped table's ProvinceReligion reads the province's religion, ordinal and group");
        Check(invoke(ck2net::kSlotProvinceReligion, nullptr, nullptr, 3) == 0 &&
                  provinceReligionSeam(3, &religionId, &religionObject, &religionGroup) == 0 &&
                  religionObject == nullptr && religionId == -1 && religionGroup == nullptr,
              "an empty province slot answers no religion through the table");

        Check(invoke(ck2net::kSlotSetCulture, character,
                     reinterpret_cast<const char*>(g_cultureNorse), 0) == 1,
              "the shipped table's SetCulture calls the engine setter");
        cultureObject = nullptr;
        Check(cultureOfSeam(character, &cultureObject) == 1 && cultureObject == g_cultureNorse,
              "the shipped table's SetCulture answers the written field back through CultureOf");
        Check(invoke(ck2net::kSlotSetCulture, character,
                     reinterpret_cast<const char*>(g_cultureNoCulture), 0) == 0 &&
                  invoke(ck2net::kSlotSetCulture, nullptr,
                         reinterpret_cast<const char*>(g_cultureNorse), 0) == 0,
              "an invalid culture or an empty character is refused by SetCulture");
        Check(invoke(ck2net::kSlotSetReligion, character,
                     reinterpret_cast<const char*>(g_religionSunni), 0) == 1,
              "the shipped table's SetReligion calls the engine setter");
        religionId = -1;
        religionObject = nullptr;
        religionGroup = nullptr;
        Check(religionOfSeam(character, ck2net::kReligionPublic, &religionId, &religionObject,
                             &religionGroup) == 1 &&
                  religionObject == g_religionSunni && religionId == 5,
              "the shipped table's SetReligion answers the written field back through ReligionOf");
        Check(invoke(ck2net::kSlotSetReligion, character,
                     reinterpret_cast<const char*>(g_religionInvalidSecret), 0) == 0 &&
                  invoke(ck2net::kSlotSetReligion, nullptr,
                         reinterpret_cast<const char*>(g_religionSunni), 0) == 0,
              "an invalid religion or an empty character is refused by SetReligion");
        FillLiveCharacter();
    }
    // The abdicate and banish effect bodies through the shipped table: the table entry reaches
    // the engine body with the parser's effect bytes and a context scoped to the character.
    {
        alignas(16) unsigned char heir[0x1F0] = {};
        alignas(16) unsigned char heirRecord[0xD70] = {};
        alignas(16) unsigned char heirWrapper[0x20] = {};
        Place(heir, ck2net::kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(ck2net::kCharacterValidBit));
        Place(heir, ck2net::kCharacterRecordOffset, static_cast<void*>(heirRecord));
        Place(heirRecord, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(heirWrapper));
        alignas(16) unsigned char title[0xA00] = {};
        void* heirs[1] = {heir};
        Place(title, ck2net::kTitleHeirBeginOffset, static_cast<void*>(heirs));
        Place(title, ck2net::kTitleHeirCountOffset, static_cast<int>(1));
        void* titles[1] = {title};
        FillLiveCharacter();
        Place(g_character, ck2net::kCharacterTitleBeginOffset, static_cast<void*>(titles));
        Place(g_character, ck2net::kCharacterTitleEndOffset, static_cast<void*>(titles + 1));

        g_abdicateBodyCalls = 0;
        Check(invoke(ck2net::kSlotAbdicate, character, nullptr, 1) == 1 &&
                  g_abdicateBodyCalls == 1 && g_abdicateBodyOperand == 1 &&
                  g_abdicateBodyCharacter == character,
              "the shipped table's Abdicate runs the engine body with the yes operand");
        unsigned char* heirFlag = static_cast<unsigned char*>(heirWrapper) +
                                  ck2net::kRealmWrapperHeirFlagOffset;
        Check((*heirFlag & ck2net::kRealmWrapperHeirFlagBit) != 0,
              "the shipped table's Abdicate body set the heir flag bit");
        Check(invoke(ck2net::kSlotAbdicate, nullptr, nullptr, 1) == 0,
              "the shipped table's Abdicate refuses an empty character");

        auto setCharacterContext = reinterpret_cast<void (*)(void*)>(
            GetProcAddress(module, "Ck2NetTest_SetCharacterContext"));
        Check(setCharacterContext != nullptr, "the character-context override seam is exported");
        if (setCharacterContext != nullptr) setCharacterContext(g_scopeLive);
        const int savedSeed = Placed<int>(g_scopeLive, ck2net::kEffectContextRandomOffset);
        Place(g_scopeLive, ck2net::kEffectContextRandomOffset, static_cast<int>(777));
        g_banishBodyCalls = 0;
        Check(invoke(ck2net::kSlotBanish, character, nullptr, 0) == 1 &&
                  g_banishBodyCalls == 1 && g_banishBodyRandomFlag == 0 &&
                  g_banishBodyReverseFlag == 0 && g_banishBodyCharacter == character &&
                  g_banishBodySeedIn == 777,
              "the shipped table's Banish runs the engine body on the yes random-courtier arm");
        const std::uint32_t first =
            static_cast<std::uint32_t>(777) * 0x343fdu + 0x269ec3u;
        const std::uint32_t second = first * 0x343fdu + 0x269ec3u;
        Check(Placed<int>(g_scopeLive, ck2net::kEffectContextRandomOffset) ==
                  static_cast<int>(second),
              "the shipped table's Banish advanced the live context's PRNG word");
        Place(g_scopeLive, ck2net::kEffectContextRandomOffset, savedSeed);
        if (setCharacterContext != nullptr) setCharacterContext(nullptr);
        Check(invoke(ck2net::kSlotBanish, nullptr, nullptr, 0) == 0,
              "the shipped table's Banish refuses an empty character");
        FillLiveCharacter();
    }
    Check(invoke(ck2net::kSlotAge, nullptr, nullptr, 0) == 0,
          "an empty character through the shipped table answers 0, not a crash");

    auto containerWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ContainerWired"));
    auto containerCount = reinterpret_cast<int (*)(int, void*)>(
        GetProcAddress(module, "Ck2NetTest_ContainerCount"));
    auto containerStep = reinterpret_cast<int (*)(int, void*, int, void**)>(
        GetProcAddress(module, "Ck2NetTest_ContainerStep"));
    auto titleRank = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_TitleRank"));
    Check(containerWired != nullptr && containerCount != nullptr && containerStep != nullptr &&
              titleRank != nullptr,
          "the container seams are exported");
    if (containerWired != nullptr && containerCount != nullptr && containerStep != nullptr &&
        titleRank != nullptr) {
        FillLiveCharacter();
        Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(g_realmWrapper));
        Place(g_realmWrapper, ck2net::kRealmWrapperObjectOffset, static_cast<void*>(g_realm));
        void* shippingTitles[3] = {static_cast<void*>(g_containerTitleA),
                                   static_cast<void*>(g_containerTitleB),
                                   static_cast<void*>(g_containerTitleC)};
        Place(g_realm, ck2net::kRealmTitleBeginOffset, static_cast<void*>(shippingTitles));
        Place(g_realm, ck2net::kRealmTitleEndOffset, static_cast<void*>(shippingTitles + 3));

        Check(containerWired() == 1,
              "the container entries are wired when the four set bodies resolve");
        Check(containerCount(ck2net::kContainerTitles, character) == 3,
              "the shipped table's ContainerCount reads the stand-in's title vector");
        void* stepElement = nullptr;
        Check(containerStep(ck2net::kContainerTitles, character, 2, &stepElement) == 3 &&
                  stepElement == shippingTitles[2],
              "the shipped table's ContainerStep hands back the element at the index");
        Check(titleRank(g_containerTitleC) == 5,
              "the shipped table's TitleRank reads the empire tier at +0x3f0");
        Check(containerCount(9, character) == -1,
              "the shipped table refuses a container number it does not know");
    }

    auto setTraitRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetTraitRegistry"));
    auto rawLearning = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_GetLearning"));
    auto rawMartial = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_GetMartial"));
    auto rawDiplomacy = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_GetDiplomacy"));
    auto rawStewardship = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_GetStewardship"));
    auto rawIntrigue = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_GetIntrigue"));
    auto rawTier = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_GetTier"));
    auto rawHasLaw = reinterpret_cast<int (*)(void*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_HasLaw"));
    Check(setTraitRegistry != nullptr && rawLearning != nullptr && rawMartial != nullptr &&
              rawDiplomacy != nullptr && rawStewardship != nullptr && rawIntrigue != nullptr &&
              rawTier != nullptr && rawHasLaw != nullptr,
          "the attribute seams are exported");
    if (setTraitRegistry != nullptr && rawLearning != nullptr && rawMartial != nullptr &&
        rawDiplomacy != nullptr && rawStewardship != nullptr && rawIntrigue != nullptr &&
        rawTier != nullptr && rawHasLaw != nullptr) {
        FillAttributeFixtures();
        setTraitRegistry(g_traitRegistryCells);
        g_pluginLog.clear();
        Check(load(&g_interface), "with the fixture registry the plugin loads again");
        Check(PluginLogged("character accessors: 86 of 92 wired to a proven offset"),
              "the attribute entries wire against the fixture registry");

        void* attribute = g_attributeCharacter;
        Place(g_attributeCharacter, ck2net::kCharacterRecordOffset, g_attributeRecord);
        Check(rawLearning(attribute) == 6,
              "Learning reads +0x1e5 + record+0x7a0/1000 - record+0x8a4/1000");
        Check(rawMartial(attribute) == 2,
              "Martial reads +0x1e2 + record+0x790/1000 - record+0x894/1000");
        Check(rawDiplomacy(attribute) == 3,
              "Diplomacy reads +0x1e1 + record+0x798/1000 - record+0x89c/1000");
        Check(rawStewardship(attribute) == 3,
              "Stewardship follows the same shape and adds the penalty only when negative");
        Check(rawIntrigue(attribute) == 4,
              "Intrigue follows the same shape, truncating a half-thousandth penalty to 0");

        Place(g_attributeCharacter, ck2net::kCharacterRecordOffset, nullptr);
        Check(rawLearning(attribute) == 7,
              "with no record Learning walks the trait vector through the registry");
        Check(rawMartial(attribute) == 5, "and Martial walks the same vector");
        Check(rawDiplomacy(attribute) == 7,
              "with no record Diplomacy walks the trait vector");
        Check(rawStewardship(attribute) == 0,
              "and a Stewardship total below zero floors at 0");
        Check(rawIntrigue(attribute) == 8, "and Intrigue walks the same vector");

        Place(g_attributeCharacter, ck2net::kCharacterTraitEndOffset,
              static_cast<void*>(g_attributeTraitIds));
        Place(g_attributeCharacter, ck2net::kCharacterLearningOffset,
              static_cast<std::int8_t>(-10));
        Check(rawLearning(attribute) == 0, "a negative total floors at 0");
        Place(g_attributeCharacter, ck2net::kCharacterTraitEndOffset,
              static_cast<void*>(g_attributeTraitIds + 1));
        Place(g_attributeCharacter, ck2net::kCharacterLearningOffset,
              static_cast<std::int8_t>(5));

        FillLiveCharacter();
        Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(g_realmWrapper));
        Place(g_realmWrapper, ck2net::kRealmWrapperObjectOffset, static_cast<void*>(g_realm));
        Place(g_character, ck2net::kCharacterCourtHeadOffset, static_cast<void*>(g_character));
        g_attributeTitles[0] = g_containerTitleA;
        g_attributeTitles[1] = g_containerTitleB;
        g_attributeTitles[2] = g_containerTitleC;
        Place(g_realm, ck2net::kRealmTitleBeginOffset, static_cast<void*>(g_attributeTitles));
        Place(g_realm, ck2net::kRealmTitleEndOffset, static_cast<void*>(g_attributeTitles + 3));
        FillContainerTitle(g_containerTitleA, 2);
        FillContainerTitle(g_containerTitleB, 4);
        FillContainerTitle(g_containerTitleC, 5);
        Check(rawTier(g_character) == 2, "GetTier reads the realm's first title at +0x3f0");
        void* emptyTitles[1] = {nullptr};
        Place(g_realm, ck2net::kRealmTitleBeginOffset, static_cast<void*>(emptyTitles));
        Place(g_realm, ck2net::kRealmTitleEndOffset, static_cast<void*>(emptyTitles));
        Check(rawTier(g_character) == 0, "no realm title is tier 0, not an invented rank");
        Place(g_realm, ck2net::kRealmTitleBeginOffset, static_cast<void*>(g_attributeTitles));
        Place(g_realm, ck2net::kRealmTitleEndOffset, static_cast<void*>(g_attributeTitles + 3));

        g_attributeLaw[0] = g_lawStandIn;
        Place(g_containerTitleA, ck2net::kTitleLawBeginOffset, static_cast<void*>(g_attributeLaw));
        Place(g_containerTitleA, ck2net::kTitleLawEndOffset,
              static_cast<void*>(g_attributeLaw + 1));
        Check(rawHasLaw(g_character, "crown_authority_2") == 1,
              "HasLaw finds the law in the realm top title's law vector");
        Check(rawHasLaw(g_character, "not_a_law") == 0,
              "a name the registry does not hold answers false");
        Place(g_containerTitleA, ck2net::kTitleLawEndOffset,
              static_cast<void*>(g_attributeLaw));
        Check(rawHasLaw(g_character, "crown_authority_2") == 0,
              "a title without the law answers false: the scan is the vector's");
    }

    auto religionWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ReligionWired"));
    auto religionOf = reinterpret_cast<int (*)(void*, int, int*, void**, void**)>(
        GetProcAddress(module, "Ck2NetTest_ReligionOf"));
    auto religionName = reinterpret_cast<int (*)(void*, int, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_ReligionName"));
    auto religionNamed = reinterpret_cast<int (*)(const char*, int, void**)>(
        GetProcAddress(module, "Ck2NetTest_ReligionNamed"));
    Check(religionWired != nullptr && religionOf != nullptr && religionName != nullptr &&
              religionNamed != nullptr,
          "the religion seams are exported");
    if (religionWired != nullptr && religionOf != nullptr && religionName != nullptr &&
        religionNamed != nullptr) {
        FillReligionFixtures();
        FillLiveCharacter();
        Place(g_character, ck2net::kCharacterReligionOffset,
              static_cast<void*>(g_religionCatholic));
        Place(g_record, ck2net::kRecordTrueReligionOffset,
              static_cast<void*>(g_religionSunni));

        Check(religionWired() == 1,
              "the religion entries are wired when the registry and its bodies resolve");

        int religionId = -1;
        void* religionObject = nullptr;
        void* religionGroup = nullptr;
        Check(religionOf(g_character, ck2net::kReligionPublic, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == 4 &&
                  religionGroup == g_religionGroupChristian,
              "kind 0 answers +0x168, the ordinal at +0x100 and the public group at +0x2f8");
        religionId = -1;
        religionObject = nullptr;
        religionGroup = nullptr;
        Check(religionOf(g_character, ck2net::kReligionSecret, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionSunni && religionId == 5 &&
                  religionGroup == g_religionGroupMuslim,
              "kind 1 answers the record's +0xd0c, a different object from +0x168, and the "
              "group that object carries at its own +0x2f8");
        religionId = -1;
        religionObject = nullptr;
        religionGroup = nullptr;
        Check(religionOf(g_character, ck2net::kReligionTrue, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionSunni && religionId == 5 &&
                  religionGroup == g_religionGroupMuslim,
              "kind 2 is the secret faith and its group when one is set");
        int sentinelCell = 0;
        Place(g_record, ck2net::kRecordTrueReligionOffset, nullptr);
        religionId = 0;
        religionObject = &sentinelCell;
        religionGroup = &sentinelCell;
        Check(religionOf(g_character, ck2net::kReligionSecret, &religionId, &religionObject,
                         &religionGroup) == 0 &&
                  religionId == -1 && religionObject == nullptr && religionGroup == nullptr,
              "kind 1 with no secret faith is a refusal, not the public one, and no group");
        Place(g_record, ck2net::kRecordTrueReligionOffset,
              static_cast<void*>(g_religionInvalidSecret));
        religionId = 0;
        religionObject = &sentinelCell;
        religionGroup = &sentinelCell;
        Check(religionOf(g_character, ck2net::kReligionSecret, &religionId, &religionObject,
                         &religionGroup) == 0 &&
                  religionId == -1 && religionObject == nullptr && religionGroup == nullptr,
              "kind 1 with a secret faith that fails its own IsValid is a refusal, and no "
              "group");
        religionId = 0;
        religionObject = &sentinelCell;
        religionGroup = &sentinelCell;
        Check(religionOf(g_character, ck2net::kReligionTrue, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == 4 &&
                  religionGroup == g_religionGroupChristian,
              "kind 2 with a secret faith that fails its own IsValid falls back to +0x168, "
              "public group and all");
        Place(g_record, ck2net::kRecordTrueReligionOffset, nullptr);
        religionId = 0;
        religionObject = &sentinelCell;
        religionGroup = &sentinelCell;
        Check(religionOf(g_character, ck2net::kReligionTrue, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == 4 &&
                  religionGroup == g_religionGroupChristian,
              "kind 2 falls back to +0x168 when the secret faith is absent, public group and "
              "all");
        Place(g_character, ck2net::kCharacterReligionOffset, nullptr);
        const int noFaithKinds[3] = {ck2net::kReligionPublic, ck2net::kReligionSecret,
                                     ck2net::kReligionTrue};
        for (int noFaithKind = 0; noFaithKind < 3; ++noFaithKind) {
            religionId = 0;
            religionObject = &sentinelCell;
            religionGroup = &sentinelCell;
            char what[96] = {};
            std::snprintf(what, sizeof(what),
                          "a character with no faith answers nothing for kind %d", noFaithKind);
            Check(religionOf(g_character, noFaithKinds[noFaithKind], &religionId,
                             &religionObject, &religionGroup) == 0 &&
                      religionId == -1 && religionObject == nullptr && religionGroup == nullptr,
                  what);
        }
        unsigned char plainReligion[0x300] = {};
        Place(plainReligion, 0, static_cast<void*>(g_religionVtable));
        std::memset(g_religionVtable, 0, sizeof(g_religionVtable));
        Place(g_character, ck2net::kCharacterReligionOffset, static_cast<void*>(plainReligion));
        religionId = 0;
        religionObject = &sentinelCell;
        religionGroup = &sentinelCell;
        Check(religionOf(g_character, ck2net::kReligionPublic, &religionId, &religionObject,
                         &religionGroup) == 0 &&
                  religionId == -1 && religionObject == nullptr && religionGroup == nullptr,
              "a religion whose own IsValid answers 0 is no religion at all, and no group");
        Check(religionOf(nullptr, ck2net::kReligionPublic, &religionId, &religionObject,
                         &religionGroup) == 0,
              "an empty character carries no religion");
        Place(g_religionVtable, ck2net::kReligionIsValidSlot,
              reinterpret_cast<void*>(&StandInReligionValid));
        Place(g_character, ck2net::kCharacterReligionOffset,
              static_cast<void*>(g_religionCatholic));
        religionId = 0;
        religionObject = &sentinelCell;
        religionGroup = &sentinelCell;
        Check(religionOf(g_character, 9, &religionId, &religionObject, &religionGroup) == 0 &&
                  religionId == -1 && religionObject == nullptr && religionGroup == nullptr,
              "a kind outside the engine's three is refused, with a faith that would "
              "otherwise answer");

        religionId = 0;
        religionObject = &sentinelCell;
        religionGroup = &sentinelCell;
        Check(religionOf(g_character, ck2net::kReligionPublic, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == 4 &&
                  religionGroup == g_religionGroupChristian,
              "an ordinal the registry's list holds this object at is the id, with the "
              "object and its own group");
        Place(g_religionCatholic, ck2net::kReligionOrdinalOffset, static_cast<std::int32_t>(9));
        Check(religionOf(g_character, ck2net::kReligionPublic, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == -1 &&
                  religionGroup == g_religionGroupChristian,
              "an ordinal past the registry's list answers -1, not a guessed id, and still "
              "answers the object and its group");
        Place(g_religionCatholic, ck2net::kReligionOrdinalOffset, static_cast<std::int32_t>(4));
        Check(religionOf(g_character, ck2net::kReligionPublic, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == 4 &&
                  religionGroup == g_religionGroupChristian,
              "with the list holding it again the ordinal is the registry's own");
        g_religionVector[4] = g_religionOrthodox;  // the list holds another object at 4
        Check(religionOf(g_character, ck2net::kReligionPublic, &religionId, &religionObject,
                         &religionGroup) == 1 &&
                  religionObject == g_religionCatholic && religionId == -1 &&
                  religionGroup == g_religionGroupChristian,
              "an ordinal whose slot holds another object answers -1, over the 4 the legal "
              "call before it wrote");
        g_religionVector[4] = g_religionCatholic;
        g_religionVector[7] = g_religionOrthodox;

        char nameBuffer[64] = {};
        Check(religionName(g_religionCatholic, ck2net::kReligionNameReligion, nameBuffer,
                           sizeof(nameBuffer)) == 8 &&
                  std::strcmp(nameBuffer, "catholic") == 0,
              "ReligionName reads the religion's own name at +0x1e8");
        Check(religionName(g_religionGroupChristian, ck2net::kReligionNameGroup, nameBuffer,
                           sizeof(nameBuffer)) == 9 &&
                  std::strcmp(nameBuffer, "christian") == 0,
              "ReligionName reads a group's name at +0x28");
        Check(religionName(g_religionCatholic, ck2net::kReligionNameReligion, nameBuffer, 4) == 3 &&
                  std::strcmp(nameBuffer, "cat") == 0,
              "a name longer than the buffer is truncated and still terminated");
        Check(religionName(nullptr, ck2net::kReligionNameReligion, nameBuffer,
                           sizeof(nameBuffer)) == -1 &&
                  religionName(g_religionCatholic, ck2net::kReligionNameReligion, nullptr,
                               0) == -1,
              "a null object or buffer is refused with -1");

        void* resolved = nullptr;
        Check(religionNamed("catholic", ck2net::kReligionNameReligion, &resolved) == 1 &&
                  resolved == g_religionCatholic,
              "ReligionNamed finds a religion by its name in the registry's flat list");
        Check(religionNamed("orthodox", ck2net::kReligionNameReligion, &resolved) == 1 &&
                  resolved == g_religionOrthodox,
              "ReligionNamed finds the second religion by its ordinal's name");
        Check(religionNamed("christian", ck2net::kReligionNameGroup, &resolved) == 1 &&
                  resolved == g_religionGroupChristian,
              "ReligionNamed finds a group through the registry's own finder");
        Check(religionNamed("not_a_religion", ck2net::kReligionNameReligion, &resolved) == 0 &&
                  resolved == nullptr,
              "a religion name the registry does not hold is a refusal");
        Check(religionNamed("not_a_group", ck2net::kReligionNameGroup, &resolved) == 0 &&
                  resolved == nullptr,
              "a group name the registry does not hold is a refusal, not the null group");
        Check(religionNamed("", ck2net::kReligionNameReligion, &resolved) == 0,
              "an empty name is refused before any lookup");
    }

    auto cultureWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_CultureWired"));
    auto cultureOf = reinterpret_cast<int (*)(void*, void**)>(
        GetProcAddress(module, "Ck2NetTest_CultureOf"));
    auto cultureName = reinterpret_cast<int (*)(void*, char*, int)>(
        GetProcAddress(module, "Ck2NetTest_CultureName"));
    auto cultureNamed = reinterpret_cast<int (*)(const char*, void**)>(
        GetProcAddress(module, "Ck2NetTest_CultureNamed"));
    Check(cultureWired != nullptr && cultureOf != nullptr && cultureName != nullptr &&
              cultureNamed != nullptr,
          "the culture seams are exported");
    if (cultureWired != nullptr && cultureOf != nullptr && cultureName != nullptr &&
        cultureNamed != nullptr) {
        FillCultureFixtures();
        FillLiveCharacter();
        Place(g_character, ck2net::kCharacterCultureOffset, static_cast<void*>(g_cultureGreek));

        Check(cultureWired() == 1,
              "the culture entries are wired when the registry and its bodies resolve");

        void* cultureObject = nullptr;
        Check(cultureOf(g_character, &cultureObject) == 1 && cultureObject == g_cultureGreek,
              "CultureOf answers the object at +0x170");
        char cultureText[64] = {};
        Check(cultureName(g_cultureGreek, cultureText, sizeof(cultureText)) == 5 &&
                  std::strcmp(cultureText, "greek") == 0,
              "CultureName reads the culture's own name at +0xc0");
        Check(cultureName(g_cultureGreek, cultureText, 4) == 3 &&
                  std::strcmp(cultureText, "gre") == 0,
              "a name longer than the buffer is truncated and still terminated");
        Check(cultureName(nullptr, cultureText, sizeof(cultureText)) == -1 &&
                  cultureName(g_cultureGreek, nullptr, 0) == -1,
              "a null object or buffer is refused with -1");

        void* cultureResolved = nullptr;
        Check(cultureNamed("greek", &cultureResolved) == 1 && cultureResolved == g_cultureGreek,
              "CultureNamed finds the culture through the registry's own finder");
        Check(cultureNamed("norse", &cultureResolved) == 1 && cultureResolved == g_cultureNorse,
              "CultureNamed finds the second culture by its name");
        Check(cultureNamed("not_a_culture", &cultureResolved) == 0 && cultureResolved == nullptr,
              "a culture name the registry does not hold is a refusal");
        Check(cultureNamed("", &cultureResolved) == 0,
              "an empty culture name is refused before any lookup");

        Place(g_character, ck2net::kCharacterCultureOffset,
              static_cast<void*>(g_cultureNoCulture));
        cultureObject = reinterpret_cast<void*>(&cultureObject);
        Check(cultureOf(g_character, &cultureObject) == 0 && cultureObject == nullptr,
              "a culture whose own IsValid answers 0 is no culture at all");
        Place(g_character, ck2net::kCharacterCultureOffset, nullptr);
        Check(cultureOf(g_character, &cultureObject) == 0, "a null culture field is no culture");
        Check(cultureOf(nullptr, &cultureObject) == 0,
              "an empty character carries no culture");
        Place(g_character, ck2net::kCharacterCultureOffset, static_cast<void*>(g_cultureGreek));
    }

    auto validScope = reinterpret_cast<int (*)(void*, int)>(
        GetProcAddress(module, "Ck2NetTest_IsValidScope"));
    Check(validScope != nullptr, "the IsValidScope seam is exported");
    if (validScope != nullptr) {
        FillLiveCharacter();
        Check(validScope(character, ck2net::kScopeValidityCharacter) == 1,
              "the shipped table's IsValidScope asks the stand-in's +0x1e9");
        g_titleValid = 1;
        Check(validScope(g_title, ck2net::kScopeValidityTitle) == 1,
              "the shipped table's IsValidScope asks the title vtable at +0x40");
        FillProvinceFixtures();
        Check(validScope(reinterpret_cast<void*>(1), ck2net::kScopeValidityProvince) == 1,
              "the shipped table's province arm answers a real capital id valid");
        Check(validScope(reinterpret_cast<void*>(3), ck2net::kScopeValidityProvince) == 0,
              "the shipped table's province arm answers an empty slot invalid");
        Check(validScope(reinterpret_cast<void*>(0), ck2net::kScopeValidityProvince) == 0,
              "the shipped table's province arm answers id 0 invalid");
        Check(validScope(
                  reinterpret_cast<void*>(static_cast<std::uintptr_t>(kStandInProvinceSlots)),
                  ck2net::kScopeValidityProvince) == 0,
              "the shipped table's province arm answers an id past the range invalid");
        Check(validScope(nullptr, ck2net::kScopeValidityTitle) == 0,
              "the shipped table's IsValidScope answers 0 for a null object");

        g_dynastyCalls = 0;
        Check(validScope(character, ck2net::kScopeValidityDynasty) == 1 && g_dynastyCalls == 1,
              "the shipped table's kind 6 answers the real dynasty's slot 9");
        Place(g_character, ck2net::kCharacterDynastyOffset, static_cast<void*>(g_noDynasty));
        Check(validScope(character, ck2net::kScopeValidityDynasty) == 0,
              "the shipped table's kind 6 answers 0 for NO_DYNASTY");
        Place(g_character, ck2net::kCharacterValidityFlagsOffset, static_cast<unsigned char>(0));
        g_dynastyCalls = 0;
        Check(validScope(character, ck2net::kScopeValidityDynasty) == 0 && g_dynastyCalls == 0,
              "the shipped table refuses an invalid character before the dynasty call");
        Place(g_character, ck2net::kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(ck2net::kCharacterValidBit));
        Place(g_character, ck2net::kCharacterDynastyOffset, nullptr);
        Check(validScope(character, ck2net::kScopeValidityDynasty) == 0,
              "the shipped table refuses a null +0xc0");
        Place(g_character, ck2net::kCharacterDynastyOffset, static_cast<void*>(g_dynasty));
    }

    g_missingWorldPointerCell = true;
    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads without the world pointer");
    FillProvinceFixtures();
    Check(validScope != nullptr &&
              validScope(reinterpret_cast<void*>(1), ck2net::kScopeValidityProvince) == 0,
          "without the world pointer a province id is refused, not guessed");
    Check(PluginLogged("world pointer"), "the refusal names the world pointer");
    Check(validScope != nullptr && validScope(character, ck2net::kScopeValidityCharacter) == 1,
          "the character arm still answers without the world pointer");
    g_missingWorldPointerCell = false;
    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads again with the world pointer");

    auto worldWired = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_WorldWired"));
    auto worldCount = reinterpret_cast<int (*)(int, const char*)>(
        GetProcAddress(module, "Ck2NetTest_WorldSourceCount"));
    auto worldStep = reinterpret_cast<int (*)(int, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_WorldSourceStep"));
    auto characterById = reinterpret_cast<int (*)(int, void**)>(
        GetProcAddress(module, "Ck2NetTest_CharacterById"));
    auto setCharacterContext = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetCharacterContext"));
    auto worldShutdown = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_WorldShutdown"));
    auto resetWorldEpoch = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetWorldEpoch"));
    Check(worldWired != nullptr && worldCount != nullptr && worldStep != nullptr &&
              characterById != nullptr && setCharacterContext != nullptr &&
              worldShutdown != nullptr && resetWorldEpoch != nullptr,
          "the world seams are exported by the harness build");
    if (worldWired != nullptr && worldCount != nullptr && worldStep != nullptr &&
        characterById != nullptr && setCharacterContext != nullptr &&
        worldShutdown != nullptr && resetWorldEpoch != nullptr) {
        setCharacterContext(g_scopeLive);
        FillWorldFixtures();
        SetWorldDate(400, 0);
        Check(worldWired() == 1, "the shipped table wired the world entries");
        Check(worldCount(ck2net::kWorldSourceCharacters, "mod_table") ==
                  kStandInWorldCharacterCount,
              "the shipped table's character source answers the stand-in vector");
        int id = -1;
        Check(worldStep(ck2net::kWorldSourceCharacters, 2, &id) ==
                      kStandInWorldCharacterCount &&
                  id == 13,
              "the shipped table's step reads the third id");
        void* object = nullptr;
        Check(characterById(11, &object) == 1 && object == g_worldCharacters[0],
              "the shipped table's ById resolves a live id");
        object = reinterpret_cast<void*>(0x1);
        Check(characterById(13, &object) == 0 && object == nullptr,
              "the shipped table's ById answers invalid for a dead id");

        Check(g_worldCtorInstalledId == 13699 && g_worldCtorDetour != nullptr,
              "the shipped load installed the world-ctor detour");
        if (g_worldCtorDetour != nullptr) {
            auto reload = reinterpret_cast<void(__cdecl*)()>(g_worldCtorDetour);
            for (int index = 0; index < kStandInWorldCharacterCount; ++index) {
                const std::uint32_t newId = static_cast<std::uint32_t>(41 + index);
                std::memcpy(g_worldCharacters[index] + ck2net::kCharacterIdOffset, &newId,
                            sizeof(newId));
            }
            reload();
            Check(worldCount(ck2net::kWorldSourceCharacters, "mod_load") ==
                      kStandInWorldCharacterCount,
                  "the source answers the same length after the reload");
            int reloaded = -1;
            Check(worldStep(ck2net::kWorldSourceCharacters, 0, &reloaded) ==
                          kStandInWorldCharacterCount &&
                      reloaded == 41,
                  "a load epoch bump on the same world pointer rebuilds the id array");

            FillWorldB();
            reload();
            Check(worldCount(ck2net::kWorldSourceCharacters, "mod_load") ==
                      kWorldBCharacterCount,
                  "swapping g_worldCell to a second world rematerialises");
            int worldBId = -1;
            Check(worldStep(ck2net::kWorldSourceCharacters, 0, &worldBId) ==
                          kWorldBCharacterCount &&
                      worldBId == kWorldBCharacterBaseId,
                  "and the array holds the second world's ids");
        }
        worldShutdown();

        setCharacterContext(nullptr);
        g_pluginLog.clear();
        void* configureObject = reinterpret_cast<void*>(0x1);
        Check(characterById(11, &configureObject) == 1 &&
                  configureObject == g_worldCharacters[0],
              "ById at Configure time (no body context) resolves a live id");
        Check(!PluginLogged("no body evaluation context"),
              "ById writes no missing-body-context refusal line");
        setCharacterContext(g_scopeLive);
    }

    resetWorldEpoch();
    g_missingWorldCtor = true;
    g_pluginLog.clear();
    load(&g_interface);
    Check(worldWired != nullptr && worldWired() == 0,
          "without the world ctor the world entries are refused");
    Check(PluginLogged("the world entries are not wired"),
          "the ctor refusal names the world entries");
    g_missingWorldCtor = false;
    load(&g_interface);  // reinstall the epoch hook before the next failure is isolated

    g_missingByIdContext = true;
    g_pluginLog.clear();
    load(&g_interface);
    Check(worldWired != nullptr && worldWired() == 1,
          "without the scope context helpers the world entries are still wired");
    void* contextlessObject = nullptr;
    Check(characterById != nullptr && characterById(11, &contextlessObject) == 1 &&
              contextlessObject == g_worldCharacters[0],
          "ById still resolves without any context helper");
    Check(PluginLogged("ScopeLink is disabled"),
          "the scope engine refusal names the missing context helpers");
    g_missingByIdContext = false;

    g_missingCharacterEntryPoints = true;
    g_pluginLog.clear();
    load(&g_interface);
    Check(worldWired != nullptr && worldWired() == 0,
          "without the by-id resolver the world entries are refused");
    Check(wired(ck2net::kSlotLanded) == 0, "without its entry point IsLanded is refused");
    Check(wired(ck2net::kSlotInCommand) == 0, "without its body InCommand is refused");
    Check(wired(ck2net::kSlotSocietyMemberOf) == 0 && wired(ck2net::kSlotSocietyRank) == 0 &&
              wired(ck2net::kSlotSocietyRankIs) == 0,
          "without the society bodies the three society slots are refused");
    Check(PluginLogged("Character accessor SocietyRank is not wired"),
          "the refusal names SocietyRank");
    Check(wired(ck2net::kSlotProvinceCulture) == 0 && wired(ck2net::kSlotProvinceReligion) == 0 &&
              wired(ck2net::kSlotSetCulture) == 0 && wired(ck2net::kSlotSetReligion) == 0,
          "without the culture/religion bodies the four culture/religion slots are refused");
    Check(PluginLogged("Character accessor SetCulture is not wired") &&
              PluginLogged("Character accessor SetReligion is not wired") &&
              PluginLogged("Character accessor ProvinceCulture is not wired"),
          "the refusals name the culture/religion accessors");
    Check(wired(ck2net::kSlotAbdicate) == 0 && wired(ck2net::kSlotBanish) == 0,
          "without the effect bodies Abdicate and Banish are refused");
    Check(PluginLogged("Character accessor Abdicate is not wired") &&
              PluginLogged("Character accessor Banish is not wired"),
          "the refusals name Abdicate and Banish");
    Check(invoke(ck2net::kSlotAbdicate, character, nullptr, 1) == 0 &&
              invoke(ck2net::kSlotBanish, character, nullptr, 0) == 0,
          "a refused Abdicate or Banish answers no data");
    Check(wired(ck2net::kSlotHasTrait) == 0 && wired(ck2net::kSlotAddTrait) == 0,
          "without the resolver HasTrait and AddTrait are refused");
    Check(wired(ck2net::kSlotTraitNamed) == 0,
          "the trait resolver's name form is refused with it");
    Check(wired(ck2net::kSlotHasTraitId) == 1,
          "the id form needs no resolver, so it stays wired");
    Check(wired(ck2net::kSlotSetWealth) == 0 && wired(ck2net::kSlotWealth) == 1,
          "without the income mutation SetWealth is refused; the read side stays");
    Check(wired(ck2net::kSlotOpinion) == 0,
          "without the opinion body OpinionOf is refused");
    Check(PluginLogged("Character accessor OpinionOf is not wired"),
          "the refusal names OpinionOf");
    Check(invoke(ck2net::kSlotOpinion, character,
                 reinterpret_cast<const char*>(character), 0) == INT_MIN,
          "the refused OpinionOf answer is INT_MIN, not a neutral 0");
    Check(PluginLogged("Character accessor IsLanded is not wired"), "the refusal names IsLanded");
    Check(PluginLogged("Character accessor HasTrait is not wired"), "the refusal names HasTrait");
    Check(PluginLogged("Character accessor SetWealth is not wired"),
          "the refusal names SetWealth");
    Check(wired(ck2net::kSlotGetVariable) == 0 && wired(ck2net::kSlotSetVariable) == 0 &&
              wired(ck2net::kSlotHasVariable) == 0 && wired(ck2net::kSlotAddVariable) == 0,
          "without the store's own bodies the four variable slots are refused");
    Check(PluginLogged("Character accessor GetVariable is not wired"),
          "the refusal names GetVariable");
    Check(wired(ck2net::kSlotHasFlag) == 0 && wired(ck2net::kSlotSetFlag) == 0 &&
              wired(ck2net::kSlotClearFlag) == 0,
          "without the flag intern bodies the three flag slots are refused");
    Check(PluginLogged("Character accessor HasFlag is not wired") &&
              PluginLogged("Character accessor SetFlag is not wired") &&
              PluginLogged("Character accessor ClearFlag is not wired"),
          "the refusals name the three flag accessors");
    Check(wired(ck2net::kSlotHasGlobalFlag) == 0 && wired(ck2net::kSlotSetGlobalFlag) == 0 &&
              wired(ck2net::kSlotClearGlobalFlag) == 0,
          "without the flag intern bodies the three global flag slots are refused");
    Check(PluginLogged("Character accessor HasGlobalFlag is not wired") &&
              PluginLogged("Character accessor SetGlobalFlag is not wired") &&
              PluginLogged("Character accessor ClearGlobalFlag is not wired"),
          "the refusals name the three global flag accessors");
    Check(wired(ck2net::kSlotFlagDaysLeft) == 0 && wired(ck2net::kSlotSetTimedFlag) == 0 &&
              wired(ck2net::kSlotReduceFlagDays) == 0 &&
              wired(ck2net::kSlotExtendFlagDays) == 0,
          "without the flag intern bodies the four timed flag slots are refused");
    Check(PluginLogged("Character accessor FlagDaysLeft is not wired") &&
              PluginLogged("Character accessor SetTimedFlag is not wired") &&
              PluginLogged("Character accessor ReduceFlagDays is not wired") &&
              PluginLogged("Character accessor ExtendFlagDays is not wired"),
          "the refusals name the four timed flag accessors");
    Check(invoke(ck2net::kSlotLanded, character, nullptr, 0) == 0,
          "a refused accessor answers no data");
    Check(invoke(ck2net::kSlotInCommand, character, nullptr, 0) == 0,
          "a refused InCommand answers no data");
    Check(PluginLogged("Character accessor InCommand is not wired"),
          "the refusal names InCommand");
    Check(invoke(ck2net::kSlotSocietyRank, character, nullptr, 0) == INT_MIN,
          "a refused SocietyRank answers INT_MIN, not a neutral rank");
    Check(invoke(ck2net::kSlotSocietyMemberOf, character, "military_knights", 0) == 0,
          "a refused SocietyMemberOf answers false");
    Check(religionWired != nullptr && religionWired() == 0,
          "without the registry the three religion entries are refused");
    Check(PluginLogged("the religion entries are not wired"),
          "the refusal says the religion handles are empty, not guessed");
    Check(cultureWired != nullptr && cultureWired() == 0,
          "without the registry the three culture entries are refused");
    Check(PluginLogged("the culture entries are not wired"),
          "the refusal says the culture handle is empty, not guessed");
    {
        void* stubCulture = reinterpret_cast<void*>(&cultureWired);
        char stubCultureName[8] = "x";
        Check(cultureOf != nullptr && cultureOf(character, &stubCulture) == 0 &&
                  stubCulture == nullptr,
              "a refused CultureOf answers no culture and clears its output");
        Check(cultureName != nullptr && cultureName(g_cultureGreek, stubCultureName,
                                                    sizeof(stubCultureName)) == -1 &&
                  stubCultureName[0] == '\0',
              "a refused CultureName answers -1 and an empty string");
        Check(cultureNamed != nullptr && cultureNamed("greek", &stubCulture) == 0 &&
                  stubCulture == nullptr,
              "a refused CultureNamed resolves nothing");
    }
    {
        int stubId = 7;
        void* stubObject = reinterpret_cast<void*>(&stubId);
        void* stubGroup = reinterpret_cast<void*>(&stubId);
        char stubName[8] = "x";
        void* stubResolved = nullptr;
        Check(religionOf != nullptr &&
                  religionOf(character, ck2net::kReligionPublic, &stubId, &stubObject,
                             &stubGroup) == 0 &&
                  stubId == -1 && stubObject == nullptr && stubGroup == nullptr,
              "a refused ReligionOf answers no religion and clears its outputs");
        Check(religionName != nullptr &&
                  religionName(g_religionCatholic, ck2net::kReligionNameReligion, stubName,
                               sizeof(stubName)) == -1 &&
                  stubName[0] == '\0',
              "a refused ReligionName answers -1 and an empty string");
        Check(religionNamed != nullptr &&
                  religionNamed("catholic", ck2net::kReligionNameReligion, &stubResolved) == 0 &&
                  stubResolved == nullptr,
              "a refused ReligionNamed resolves nothing");
    }

    g_missingCharacterEntryPoints = false;
    g_missingVariableResolver = true;
    g_pluginLog.clear();
    load(&g_interface);
    Check(wired(ck2net::kSlotHasVariable) == 0 && wired(ck2net::kSlotGetVariable) == 0 &&
              wired(ck2net::kSlotAddVariable) == 0 && wired(ck2net::kSlotSetVariable) == 0,
          "without the store resolver the four variable slots are refused");
    Check(PluginLogged("Character accessor GetVariable is not wired"),
          "the resolver refusal names GetVariable");
    Check(wired(ck2net::kSlotAge) == 1 && wired(ck2net::kSlotWealth) == 1,
          "and the accessors that do not read the store stay wired");
    g_missingVariableResolver = false;

    g_missingCharacterEntryPoints = false;
    g_missingCharacterIds = true;
    g_pluginLog.clear();
    load(&g_interface);
    Check(wired(ck2net::kSlotAge) == 0 && wired(ck2net::kSlotWealth) == 0 &&
              wired(ck2net::kSlotIsValid) == 0,
          "without the bodies that prove them, Age, Wealth and IsValid are refused");
    Check(wired(ck2net::kSlotAi) == 0,
          "without the ids that witness it, `ai` is refused");
    Check(PluginLogged("Character accessor GetAge is not wired"), "the refusal names GetAge");
    Check(PluginLogged("Character accessor GetWealth is not wired"),
          "the refusal names GetWealth");
    Check(containerWired != nullptr && containerWired() == 0,
          "without the set bodies the container entries are refused");
    Check(PluginLogged("the character container entries are not wired"),
          "the refusal says the container walks are empty, not guessed");
    Check(validScope != nullptr && validScope(character, ck2net::kScopeValidityCharacter) == 0,
          "without the character bit's proving body IsValidScope is refused");
    Check(PluginLogged("the IsValidScope entry is not wired"),
          "the IsValidScope refusal says every kind answers no data");
    Check(containerCount != nullptr && containerCount(ck2net::kContainerTitles, character) == 0 &&
              titleRank != nullptr && titleRank(g_containerTitleC) == 0,
          "a refused container entry answers an empty set and no rank");
    Check(PluginLogged("Count answers 0 and every walk is empty, not data"),
          "the empty stub says it is not data, once");

    g_missingCharacterIds = false;
    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads again with the full library");
    Check(wired(ck2net::kSlotLanded) == 1, "and IsLanded is wired again");
    Check(wired(ck2net::kSlotAge) == 1, "and GetAge is wired again");
    Check(wired(ck2net::kSlotAi) == 1, "and `ai` is wired again");
    Check(containerWired != nullptr && containerWired() == 1, "and the containers are wired again");

    // Artifacts: without the pinned-image cells the four slots stay on their stubs; a missing
    // artifact id does the same and each refusal names the accessor.
    if (setArtifactCells != nullptr) {
        setArtifactCells(nullptr, nullptr, nullptr, nullptr);
        g_pluginLog.clear();
        Check(load(&g_interface), "without the artifact cells the plugin loads again");
        Check(wired(ck2net::kSlotHasArtifact) == 0 && wired(ck2net::kSlotAddArtifact) == 0 &&
                  wired(ck2net::kSlotDestroyArtifact) == 0 &&
                  wired(ck2net::kSlotArtifactSet) == 0,
              "an unpinned image leaves the four artifact slots on their stubs");
        Check(PluginLogged("the artifact entries are not wired") &&
                  PluginLogged("Character accessor HasArtifact is not wired") &&
                  PluginLogged("Character accessor AddArtifact is not wired") &&
                  PluginLogged("Character accessor DestroyArtifact is not wired") &&
                  PluginLogged("Character accessor ArtifactSet is not wired"),
              "the artifact refusals name the four accessors");
        setArtifactCells(&g_artifactCellStorage, &g_artifactCellStorage, &g_artifactCellStorage,
                         &g_artifactCellStorage);
    }
    g_missingArtifactIds = true;
    g_pluginLog.clear();
    Check(load(&g_interface), "without the artifact ids the plugin loads again");
    Check(wired(ck2net::kSlotHasArtifact) == 0 && wired(ck2net::kSlotAddArtifact) == 0 &&
              wired(ck2net::kSlotDestroyArtifact) == 0 && wired(ck2net::kSlotArtifactSet) == 0,
          "without the artifact ids the four slots are refused");
    Check(PluginLogged("Character accessor HasArtifact is not wired") &&
              PluginLogged("the artifact entries are not wired"),
          "the missing-id refusal names the artifact entries");
    g_missingArtifactIds = false;
    g_pluginLog.clear();
    Check(load(&g_interface), "the plugin loads again with the artifact ids");
    Check(wired(ck2net::kSlotHasArtifact) == 1 && wired(ck2net::kSlotAddArtifact) == 1 &&
              wired(ck2net::kSlotDestroyArtifact) == 1 && wired(ck2net::kSlotArtifactSet) == 1,
          "and the four artifact slots are wired again");

    RunTitleTests(module, load);
}

}  // namespace ck2net_test
