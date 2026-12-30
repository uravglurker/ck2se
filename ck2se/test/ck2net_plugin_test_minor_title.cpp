// The minor-title registration: the finder id and the four clause bodies at their slots.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

void RunMinorTitleTests(HMODULE module) {
    std::printf("\n[minor title: the finder id and the four clause slots]\n");
    using namespace ck2net;
    using namespace ck2net::content;

    auto registerTitle = reinterpret_cast<int (*)(const char*, const char*, int,
                                                   const DeclaredField*, int, void*, void*,
                                                   void*, void*, void*, void*, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_RegisterMinorTitle"));
    auto attach = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_AttachMinorTitleClauses"));
    auto findAddress = reinterpret_cast<unsigned long long (*)()>(
        GetProcAddress(module, "Ck2NetTest_MinorTitleFindAddress"));
    auto setContentRegistry = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetContentRegistry"));
    auto clauseLive = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_ClauseLive"));
    auto clearPending = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClearPendingContent"));
    auto destroyClauses = reinterpret_cast<int (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_DestroyMinorTitleClauses"));
    auto applyContent = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyContent"));
    auto resetApplied = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetContentApplied"));
    auto setTitleDatabase = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_SetMinorTitleDatabase"));
    auto grantTitle = reinterpret_cast<unsigned char (*)(void*, const char*)>(
        GetProcAddress(module, "Ck2NetTest_GrantMinorTitle"));
    auto invoke = reinterpret_cast<int (*)(int, void*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_Invoke"));
    auto load = reinterpret_cast<bool (*)(const Ck2seInterface*)>(
        GetProcAddress(module, "Ck2sePlugin_Load"));
    auto setDefinitionClause = reinterpret_cast<int (*)(const char*, const char*, const char*,
                                                        const char*, int, void*, void*)>(
        GetProcAddress(module, "Ck2NetTest_SetDefinitionClause"));
    auto applyPendingClauses = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ApplyPendingDefinitionClauses"));
    auto clauseFrees = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_ClauseFrees"));
    Check(registerTitle != nullptr && attach != nullptr && findAddress != nullptr &&
              setContentRegistry != nullptr && clauseLive != nullptr && clearPending != nullptr &&
              destroyClauses != nullptr && applyContent != nullptr && resetApplied != nullptr &&
              setTitleDatabase != nullptr && grantTitle != nullptr && invoke != nullptr &&
              load != nullptr && setDefinitionClause != nullptr &&
              applyPendingClauses != nullptr && clauseFrees != nullptr,
          "the minor-title seams are exported");
    if (registerTitle == nullptr || attach == nullptr || findAddress == nullptr ||
        setContentRegistry == nullptr || clauseLive == nullptr || clearPending == nullptr ||
        destroyClauses == nullptr || applyContent == nullptr || resetApplied == nullptr ||
        setTitleDatabase == nullptr || grantTitle == nullptr || invoke == nullptr ||
        load == nullptr || setDefinitionClause == nullptr || applyPendingClauses == nullptr ||
        clauseFrees == nullptr)
        return;
    clearPending();

    // 18147 is FUN_140A87680 in the CK2AL map; 18148 is FUN_140A87780, a vector walker. The
    // harness answers only the finder, so the resolved address names which id the plugin holds.
    Check(findAddress() == reinterpret_cast<unsigned long long>(&StandInMinorTitleFind),
          "kIdMinorTitleFindName resolves to the title DB's own finder (18147 = 0x140A87680), "
          "not to the walker at 18148");

    // The read, end to end over the real applier: a title declared at the table entry the managed
    // MinorTitle API reaches is constructed into the title database with the next ordinal above
    // every shipped one; the engine's give path then writes that ordinal's byte, and the member
    // answers by name.
    {
        ResetMinorTitleStandIn();
        SeedMinorTitleStandIn("title_regent", 24, 1, 0);
        SeedMinorTitleStandIn("title_china_emperor", 61, 0, 1);
        setContentRegistry(MinorTitleStandInSlot());

        DeclaredField opinion{};
        opinion.field = "opinion_effect";
        opinion.type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
        opinion.integer = 20;
        Check(registerTitle("testmod", "title_court_healer", 100, &opinion, 1, nullptr,
                            nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == 1,
              "a C#-shaped minor title declares through the table entry with no clause bodies");
        applyContent();
        Check(PluginLogged("content append: 1 kind(s)"),
              "the real applier runs the declaration into the title database");
        void* healer = FindMinorTitleStandIn("title_court_healer");
        unsigned short healerOrdinal = 0;
        if (healer != nullptr)
            std::memcpy(&healerOrdinal,
                        static_cast<unsigned char*>(healer) + ck2net::kTitleOrdinalOffset,
                        sizeof(healerOrdinal));
        Check(healer != nullptr && healerOrdinal == 62,
              "the registered title carries ordinal 62 - above the shipped 24 and 61");

        FillLiveCharacter();
        alignas(16) unsigned char minorTitleBytes[0x100] = {};
        Place(g_record, ck2net::kCharacterMinorTitleArrayOffset,
              static_cast<void*>(minorTitleBytes));
        setTitleDatabase(MinorTitleStandInSlot());
        Check(load(&g_interface), "with the title database the plugin rebuilds its engine");
        Check(invoke(ck2net::kSlotHasMinorTitle, g_character, "title_court_healer", 0) == 0,
              "before the grant the registered title's byte is 0");
        Check(grantTitle(g_character, "title_court_healer") == 1,
              "the engine's give path runs over the registered definition");
        Check(invoke(ck2net::kSlotHasMinorTitle, g_character, "title_court_healer", 0) == 1,
              "after the grant HasMinorTitle answers the registered title by name");
        Check(invoke(ck2net::kSlotHasMinorTitle, g_character, "title_regent", 0) == 0,
              "a shipped title the character does not hold still answers 0");
        Check(grantTitle(g_character, "title_regent") == 1, "the shipped title grants too");
        Check(invoke(ck2net::kSlotHasMinorTitle, g_character, "title_regent", 0) == 1,
              "the shipped title answers on its own ordinal 24, not the registered one");
        Check(invoke(ck2net::kSlotHasMinorTitle, g_character, "no_such_title", 0) == 0,
              "an unknown name answers 0, one answer");
        clearPending();
        resetApplied();
        setContentRegistry(nullptr);
        ResetMinorTitleStandIn();
    }

    // The registry the attach walks: two shipped-shaped definitions (one voter, one offmap
    // holder) and the two titles this test registers. The healer's four blocks carry a class;
    // the gardener's do not, so its attach must refuse one line per slot.
    ResetMinorTitleStandIn();
    SeedMinorTitleStandIn("title_regent", 24, 1, 0);
    SeedMinorTitleStandIn("title_china_emperor", 61, 0, 1);
    void* healer = SeedMinorTitleStandIn("title_court_healer", 62, 0, 0);
    void* gardener = SeedMinorTitleStandIn("title_court_master_gardener", 63, 0, 0);
    Check(healer != nullptr && gardener != nullptr,
          "the stand-in title DB carries both titles the attach must find");

    struct Slot {
        const char* name;
        std::size_t offset;
    };
    const Slot slots[4] = {{"allowed_to_hold", 0x2f8},
                           {"allowed_to_grant", 0x358},
                           {"gain_effect", 0x118},
                           {"lose_effect", 0x178}};
    auto* bare = static_cast<unsigned char*>(gardener);
    for (const Slot& slot : slots) {
        void* noClass = nullptr;
        std::memcpy(bare + slot.offset, &noClass, sizeof(noClass));
    }

    DeclaredField fields[2] = {};
    fields[0].field = "opinion_effect";
    fields[0].type = static_cast<std::uint32_t>(Ck2NetValueType::Int32);
    fields[0].integer = 20;
    fields[1].field = "monthly_salary";
    fields[1].type = static_cast<std::uint32_t>(Ck2NetValueType::Int64);
    fields[1].integer = 1638;  // 0.05 in the Q15 store
    int state = 1;
    int holdBody = 2;
    int grantBody = 3;
    int gainBody = 4;
    int loseBody = 5;

    // The registration resolves the title database's rva, as the game's process always can, and
    // refuses a host that is not the game; the attach below dereferences the same stand-in.
    setContentRegistry(MinorTitleStandInSlot());
    const int registered = registerTitle("testmod", "title_court_healer", 100, fields, 2,
                                         &holdBody, &state, &grantBody, &state, &gainBody,
                                         &state, &loseBody, &state);
    Check(registered == 1, "title_court_healer records with its numbers and its four bodies");
    Check(PluginLogged("recorded for the append window") &&
              PluginLogged("allowed_to_hold yes, allowed_to_grant yes, gain_effect yes, "
                           "lose_effect yes"),
          "the record line names the four bodies it was handed");
    Check(registerTitle("testmod", "title_court_master_gardener", 101, fields, 2, &holdBody,
                        &state, &grantBody, &state, &gainBody, &state, &loseBody, &state) == 1,
          "a second title records");

    const int liveBefore = clauseLive();
    Check(attach() == 2, "the attach runs over both pending registrations");
    setContentRegistry(nullptr);

    for (const Slot& slot : slots) {
        char what[192];
        std::snprintf(what, sizeof(what), "%s: one body in the block at +0x%zx", slot.name,
                      slot.offset);
        Check(MinorTitleStandInChildren(healer, slot.offset) == 1, what);
    }
    Check(clauseLive() - liveBefore == 4,
          "the four bodies are four live clauses, not four pushes of one object");
    Check(PluginLogged("allowed_to_hold body attached at the definition+0x2f8") &&
              PluginLogged("gain_effect body attached at the definition+0x118"),
          "each attach names its slot in one line");

    Check(MinorTitleStandInChildren(gardener, 0x2f8) == 0 && clauseLive() - liveBefore == 4,
          "a block with no class attaches nothing and builds no clause");
    Check(PluginLogged("allowed_to_hold block at +0x2f8 has no class"),
          "the refusal names the slot and its offset");

    // The four clauses are torn down and the window is emptied, so the run's clause balance
    // closes and the Configure that follows registers the sample's own titles.
    const int destroyedClauses = destroyClauses(healer);
    if (destroyedClauses != 4 || clauseLive() != liveBefore)
        std::printf("  (destroyed %d, live %d before %d)\n", destroyedClauses, clauseLive(),
                    liveBefore);
    Check(destroyedClauses == 4 && clauseLive() == liveBefore,
          "the four attached clauses are destroyed, leaving no live clause behind");
    clearPending();
    Check(attach() == 0, "the harness leaves the pending window empty for the next Configure");

    // The minor-title descriptor carries the four clause rows, so the generic DefinitionClause
    // seam reaches the same slots the hand members attach to: Attach appends, Replace destroys
    // the existing children first, and a clause key sent as a field is refused at registration.
    {
        ResetMinorTitleStandIn();
        SeedMinorTitleStandIn("title_regent", 24, 1, 0);
        void* probe = SeedMinorTitleStandIn("title_court_healer", 62, 0, 0);
        setContentRegistry(MinorTitleStandInSlot());
        Check(probe != nullptr, "clause: the shipped-shaped minor title seeds");

        DeclaredField clauseAsField{};
        clauseAsField.field = "gain_effect";
        clauseAsField.type = static_cast<std::uint32_t>(Ck2NetValueType::ClauseEffect);
        Check(registerTitle("testmod", "title_court_healer", 100, &clauseAsField, 1, nullptr,
                            nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr) == 0 &&
                  PluginLogged("field 'gain_effect' is a clause slot; set the clause body "
                               "instead of a field"),
              "clause: a clause key sent as a field is refused at registration");

        int probeState = 21;
        int probeBody = 22;
        const int probeLive = clauseLive();
        Check(setDefinitionClause("minor_title", "testmod", "title_court_healer", "gain_effect", 0,
                                  &probeBody, &probeState) == 1 &&
                  setDefinitionClause("minor_title", "testmod", "title_court_healer",
                                      "allowed_to_hold", 0, &probeBody, &probeState) == 1,
              "clause: DefinitionClause records an effect and a trigger slot on a minor title");
        Check(applyPendingClauses() == 2 && MinorTitleStandInChildren(probe, 0x118) == 1 &&
                  MinorTitleStandInChildren(probe, 0x2f8) == 1 &&
                  clauseLive() == probeLive + 2,
              "clause attach: the generic seam installs into the effect and trigger blocks");
        Check(PluginLogged("gain_effect effect clause installed in the block at +0x118") &&
                  PluginLogged("allowed_to_hold trigger clause installed in the block at +0x2f8"),
              "clause attach: each install names the slot and offset");

        clearPending();
        int probeBody2 = 23;
        const int freesBefore = clauseFrees();
        Check(setDefinitionClause("minor_title", "testmod", "title_court_healer", "gain_effect", 1,
                                  &probeBody2, &probeState) == 1 &&
                  applyPendingClauses() == 1 &&
                  MinorTitleStandInChildren(probe, 0x118) == 1 &&
                  clauseFrees() == freesBefore + 1,
              "clause replace: the existing child is destroyed and one managed clause installed");

        clearPending();
        int probeHand = 24;
        Check(registerTitle("testmod", "title_court_healer", 100, nullptr, 0, &probeHand,
                            &probeState, nullptr, nullptr, &probeHand, &probeState, nullptr,
                            nullptr) == 1 &&
                  attach() == 1,
              "hand path: a minor title still registers and attaches its own clause bodies");
        Check(MinorTitleStandInChildren(probe, 0x2f8) == 2 &&
                  MinorTitleStandInChildren(probe, 0x358) == 0 &&
                  MinorTitleStandInChildren(probe, 0x118) == 2,
              "hand path: the hand allowed_to_hold and gain_effect bodies append beside the "
              "generic installs");

        const int probeDestroyed = destroyClauses(probe);
        Check(probeDestroyed == 4 && clauseLive() == probeLive,
              "clause: tearing the blocks down leaves the clause balance closed");
        clearPending();
        setContentRegistry(nullptr);
        ResetMinorTitleStandIn();
    }

    // `has_job_title`, `has_plot` and `num_of_count_titles`: the three reads beside the minor
    // title, over the same stand-in database and the fixtures' record/realm.
    {
        ResetMinorTitleStandIn();
        void* spiritual = SeedJobTitleStandIn("job_spiritual", 0);
        SeedJobTitleStandIn("job_chancellor", 1);
        FillLiveCharacter();
        Place(g_record, ck2net::kCharacterJobTitleOffset, spiritual);
        setTitleDatabase(MinorTitleStandInSlot());
        Check(load(&g_interface), "the engine rebuilds over the job-title hash");
        Check(invoke(ck2net::kSlotHasJobTitle, g_character, "job_spiritual", 0) == 1,
              "has_job_title answers the held job title's own ordinal");
        Check(invoke(ck2net::kSlotHasJobTitle, g_character, "job_chancellor", 0) == 0,
              "another job title's ordinal is not the held object");
        Check(invoke(ck2net::kSlotHasJobTitle, g_character, "no_such_job", 0) == 0,
              "an unknown job title answers 0");

        alignas(16) unsigned char definition[0x10] = {};
        alignas(16) unsigned char plot[0x30] = {};
        Place(plot, ck2net::kPlotDefinitionOffset, static_cast<void*>(definition));
        Place(g_record, ck2net::kRecordPlotOffset, static_cast<void*>(plot));
        SetPlotDefinitionStandIn("plot_gain_title", definition);
        Check(invoke(ck2net::kSlotHasPlot, g_character, "plot_gain_title", 0) == 1,
              "has_plot answers the definition the character's plot points at");
        Check(invoke(ck2net::kSlotHasPlot, g_character, "plot_kill_spouse", 0) == 0,
              "a different plot definition answers 0");

        alignas(16) unsigned char county[0x400] = {};
        alignas(16) unsigned char duchy[0x400] = {};
        Place(county, ck2net::kTitleKindOffset, static_cast<std::int32_t>(2));
        Place(duchy, ck2net::kTitleKindOffset, static_cast<std::int32_t>(3));
        void* titles[2] = {county, duchy};
        alignas(16) unsigned char realm[0x48] = {};
        Place(realm, ck2net::kRealmTitleBeginOffset, static_cast<void*>(titles));
        Place(realm, ck2net::kRealmTitleEndOffset, static_cast<void*>(titles + 2));
        alignas(16) unsigned char wrapper[0x10] = {};
        Place(wrapper, ck2net::kRealmWrapperObjectOffset, static_cast<void*>(realm));
        Place(g_record, ck2net::kRecordRealmWrapperOffset, static_cast<void*>(wrapper));
        Check(invoke(ck2net::kSlotNumOfCountTitles, g_character, nullptr, 0) == 1,
              "num_of_count_titles counts the realm vector's county-tier entry only");
        ResetMinorTitleStandIn();
    }

    // GET /game/minor-titles, GET /game/character/{id}/minor-titles and
    // POST /game/character/{id}/minor-title (ABI 185): the route lists the title DB's minor
    // titles, filters by the character's ordinal byte array, and writes through the engine's
    // grant and revoke bodies.
    {
        auto route = reinterpret_cast<unsigned char (*)(int, int, const char*, int, void*, int,
                                                        int*, int*, int*)>(
            GetProcAddress(module, "Ck2NetTest_MinorTitleRoute"));
        Check(route != nullptr, "the minor-title route seam is exported");
        if (route != nullptr) {
            void* savedWorldCell = g_worldCell;
            void* savedIdlerCell = g_idlerCell;
            unsigned char savedCharacter[0x1F0];
            std::memcpy(savedCharacter, g_worldCharacters[0], sizeof(savedCharacter));
            FillWorldFixtures();
            alignas(16) unsigned char record[0xD70] = {};
            alignas(16) unsigned char heldArray[0x100] = {};
            std::memset(g_worldCharacters[0], 0, 0x1F0);
            Place(g_worldCharacters[0], ck2net::kCharacterIdOffset,
                  static_cast<std::uint32_t>(kStandInWorldCharacterBaseId));
            Place(g_worldCharacters[0], ck2net::kCharacterValidityFlagsOffset,
                  ck2net::kCharacterValidBit);
            Place(g_worldCharacters[0], ck2net::kCharacterRecordOffset,
                  static_cast<void*>(record));
            Place(record, ck2net::kCharacterMinorTitleArrayOffset,
                  static_cast<void*>(heldArray));
            int idlerToken = 0;
            g_worldCell = g_world;
            g_idlerCell = &idlerToken;

            ResetMinorTitleStandIn();
            SeedMinorTitleStandIn("title_regent", 24, 0, 0);
            SeedMinorTitleStandIn("title_court_healer", 62, 0, 0);
            setTitleDatabase(MinorTitleStandInSlot());
            Check(load(&g_interface), "the engine rebuilds over the route's minor-title database");

            auto intAt = [](const std::vector<unsigned char>& bytes, std::size_t at) {
                int value = 0;
                if (at + 4 <= bytes.size()) std::memcpy(&value, bytes.data() + at, sizeof(value));
                return value;
            };
            auto stringAt = [](const std::vector<unsigned char>& bytes, int offset) {
                if (offset < 0 || static_cast<std::size_t>(offset) >= bytes.size())
                    return std::string();
                return std::string(reinterpret_cast<const char*>(bytes.data() + offset));
            };
            auto readList = [&](int operation, int characterId,
                                std::vector<unsigned char>& bytes) -> unsigned char {
                bytes.clear();
                int required = 0;
                unsigned char status = route(operation, characterId, nullptr, 0, nullptr, 0,
                                             &required, nullptr, nullptr);
                if (status != 4) return status;
                bytes.assign(static_cast<std::size_t>(required), 0);
                int got = 0;
                status = route(operation, characterId, nullptr, 0, bytes.data(), required, &got,
                               nullptr, nullptr);
                if (got != required) return 5;
                return status;
            };

            g_worldCell = nullptr;
            Check(route(0, 0, nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr) == 1,
                  "a missing world cell answers launcher");
            g_worldCell = g_world;
            g_idlerCell = nullptr;
            Check(route(0, 0, nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr) == 2,
                  "a world with no session idler answers mainMenu");
            g_idlerCell = &idlerToken;

            std::vector<unsigned char> bytes;
            Check(readList(0, 0, bytes) == 0, "the declared minor-title list reads");
            Check(intAt(bytes, 0) == 1 && intAt(bytes, 4) == 24 && intAt(bytes, 8) == 16 &&
                      intAt(bytes, 12) == 2 && intAt(bytes, 16) == 24 &&
                      intAt(bytes, 20) == 0,
                  "the list header is version 1, 24 bytes, record 16, two titles, character 0");
            Check(stringAt(bytes, intAt(bytes, 24)) == "title_regent" &&
                      intAt(bytes, 28) == 24 && intAt(bytes, 32) == 1 &&
                      intAt(bytes, 36) == 1,
                  "title_regent carries its ordinal and its two present clause flags");
            Check(stringAt(bytes, intAt(bytes, 40)) == "title_court_healer" &&
                      intAt(bytes, 44) == 62 && intAt(bytes, 48) == 1 &&
                      intAt(bytes, 52) == 1,
                  "title_court_healer follows with ordinal 62");
            int written = 0;
            unsigned char tinyBuffer[4] = {};
            Check(route(0, 0, nullptr, 0, tinyBuffer, static_cast<int>(sizeof(tinyBuffer)),
                        &written, nullptr, nullptr) == 4 &&
                      written > static_cast<int>(sizeof(tinyBuffer)),
                  "a small list buffer answers 4 and the required byte count");

            Check(readList(1, kStandInWorldCharacterBaseId, bytes) == 0 &&
                      intAt(bytes, 12) == 0 && intAt(bytes, 20) == kStandInWorldCharacterBaseId,
                  "a fresh character holds no minor titles");
            Check(readList(1, 0, bytes) == 8, "a zero character id on the held list is invalid");
            Check(readList(1, 99, bytes) == 6, "an unknown character on the held list answers 6");

            int ordinal = -1;
            int held = -1;
            Check(route(2, kStandInWorldCharacterBaseId, "title_court_healer", 1, nullptr, 0,
                        nullptr, &ordinal, &held) == 0 &&
                      ordinal == 62 && held == 1,
                  "granting title_court_healer runs the engine grant writer and reports held");
            Check(readList(1, kStandInWorldCharacterBaseId, bytes) == 0 &&
                      intAt(bytes, 12) == 1 &&
                      stringAt(bytes, intAt(bytes, 24)) == "title_court_healer" &&
                      intAt(bytes, 28) == 62,
                  "the held list answers the granted title");
            Check(route(2, kStandInWorldCharacterBaseId, "title_regent", 1, nullptr, 0, nullptr,
                        &ordinal, &held) == 0 &&
                      ordinal == 24 && held == 1,
                  "a shipped title grants on its own ordinal");
            Check(readList(1, kStandInWorldCharacterBaseId, bytes) == 0 &&
                      intAt(bytes, 12) == 2,
                  "both held titles are listed");
            Check(route(2, kStandInWorldCharacterBaseId, "title_court_healer", 0, nullptr, 0,
                        nullptr, &ordinal, &held) == 0 &&
                      ordinal == 62 && held == 0,
                  "revoking title_court_healer runs the engine revoke writer and reports clear");
            Check(readList(1, kStandInWorldCharacterBaseId, bytes) == 0 &&
                      intAt(bytes, 12) == 1 &&
                      stringAt(bytes, intAt(bytes, 24)) == "title_regent",
                  "the held list drops the revoked title and keeps the other");
            Check(route(2, kStandInWorldCharacterBaseId, "title_regent", 0, nullptr, 0, nullptr,
                        &ordinal, &held) == 0 &&
                      held == 0,
                  "revoking the second title clears it too");
            Check(route(2, kStandInWorldCharacterBaseId, "no_such_title", 1, nullptr, 0, nullptr,
                        &ordinal, &held) == 7,
                  "an unknown minor title answers 7");
            Check(route(2, 99, "title_regent", 1, nullptr, 0, nullptr, &ordinal, &held) == 6,
                  "an unknown character on a write answers 6");
            Check(route(2, kStandInWorldCharacterBaseId, "title_regent", 2, nullptr, 0, nullptr,
                        &ordinal, &held) == 8 &&
                      route(9, 0, nullptr, 0, nullptr, 0, nullptr, nullptr, nullptr) == 8,
                  "a bad grant flag or operation is an invalid request");

            g_worldCell = savedWorldCell;
            g_idlerCell = savedIdlerCell;
            std::memcpy(g_worldCharacters[0], savedCharacter, sizeof(savedCharacter));
            ResetMinorTitleStandIn();
        }
    }

    // GET /game/character/{id}/opinion/{otherId} (ABI 187): the route returns the engine opinion
    // body's total plus the pair's active opinion rows (name from the definition std::string at
    // +0x10 in both inline and heap forms, value at +0x54, row count at +0x3c, removed rows
    // skipped) and fails closed on an absent id or a bad buffer.
    {
        auto route = reinterpret_cast<unsigned char (*)(int, int, void*, int, int*)>(
            GetProcAddress(module, "Ck2NetTest_ReadCharacterOpinion"));
        Check(route != nullptr, "the character opinion route seam is exported");
        if (route != nullptr) {
            void* savedWorldCell = g_worldCell;
            void* savedIdlerCell = g_idlerCell;
            unsigned char savedCharacters[kStandInWorldCharacterCount][0x1F0];
            for (int index = 0; index < kStandInWorldCharacterCount; ++index)
                std::memcpy(savedCharacters[index], g_worldCharacters[index], 0x1F0);
            FillWorldFixtures();
            std::memset(g_worldCharacters[0], 0, 0x1F0);
            std::memset(g_worldCharacters[1], 0, 0x1F0);
            alignas(16) unsigned char recordA[0xD70] = {};
            alignas(16) unsigned char recordB[0xD70] = {};
            Place(g_worldCharacters[0], ck2net::kCharacterIdOffset,
                  static_cast<std::uint32_t>(11));
            Place(g_worldCharacters[0], ck2net::kCharacterValidityFlagsOffset,
                  ck2net::kCharacterValidBit);
            Place(g_worldCharacters[0], ck2net::kCharacterRecordOffset,
                  static_cast<void*>(recordA));
            Place(g_worldCharacters[1], ck2net::kCharacterIdOffset,
                  static_cast<std::uint32_t>(12));
            Place(g_worldCharacters[1], ck2net::kCharacterValidityFlagsOffset,
                  ck2net::kCharacterValidBit);
            Place(g_worldCharacters[1], ck2net::kCharacterRecordOffset,
                  static_cast<void*>(recordB));
            int idlerToken = 0;
            g_worldCell = g_world;
            g_idlerCell = &idlerToken;

            alignas(16) unsigned char typeInline[0x70] = {};
            alignas(16) unsigned char typeHeap[0x70] = {};
            static char heapName[] = "training_yard_pos";
            std::memcpy(typeInline + ck2net::kOpinionDefinitionNameOffset, "library_pos", 11);
            Place(typeInline, ck2net::kOpinionDefinitionNameOffset + 0x10,
                  static_cast<std::size_t>(11));
            Place(typeInline, ck2net::kOpinionDefinitionNameOffset + 0x18,
                  static_cast<std::size_t>(0xf));
            Place(typeInline, ck2net::kOpinionDefinitionValueOffset,
                  static_cast<std::int32_t>(5));
            Place(typeHeap, ck2net::kOpinionDefinitionNameOffset,
                  static_cast<const char*>(heapName));
            Place(typeHeap, ck2net::kOpinionDefinitionNameOffset + 0x10,
                  static_cast<std::size_t>(17));
            Place(typeHeap, ck2net::kOpinionDefinitionNameOffset + 0x18,
                  static_cast<std::size_t>(17));
            Place(typeHeap, ck2net::kOpinionDefinitionValueOffset,
                  static_cast<std::int32_t>(20));

            alignas(16) unsigned char rows[3][0x48] = {};
            Place(rows[0], ck2net::kOpinionRowTypeOffset, static_cast<void*>(typeHeap));
            Place(rows[0], ck2net::kOpinionRowCountOffset, static_cast<std::int16_t>(1));
            Place(rows[0], ck2net::kOpinionRowRemovedOffset, static_cast<unsigned char>(0));
            Place(rows[1], ck2net::kOpinionRowTypeOffset, static_cast<void*>(typeInline));
            Place(rows[1], ck2net::kOpinionRowCountOffset, static_cast<std::int16_t>(2));
            Place(rows[1], ck2net::kOpinionRowRemovedOffset, static_cast<unsigned char>(0));
            Place(rows[2], ck2net::kOpinionRowTypeOffset, static_cast<void*>(typeInline));
            Place(rows[2], ck2net::kOpinionRowCountOffset, static_cast<std::int16_t>(3));
            Place(rows[2], ck2net::kOpinionRowRemovedOffset, static_cast<unsigned char>(1));

            alignas(16) unsigned char list[0x68] = {};
            void* rowPointers[3] = {rows[0], rows[1], rows[2]};
            Place(list, ck2net::kOpinionRowListBeginOffset,
                  static_cast<void*>(rowPointers));
            Place(list, ck2net::kOpinionRowListEndOffset,
                  static_cast<void*>(rowPointers + 3));
            alignas(16) unsigned char entry[0x18] = {};
            Place(entry, 0, static_cast<void*>(g_worldCharacters[1]));
            Place(entry, 8, static_cast<void*>(list));
            Place(recordA, ck2net::kRecordOpinionMapBeginOffset, static_cast<void*>(entry));
            Place(recordA, ck2net::kRecordOpinionMapEndOffset,
                  static_cast<void*>(entry + 0x18));

            auto intAt = [](const std::vector<unsigned char>& bytes, std::size_t at) {
                int value = 0;
                if (at + 4 <= bytes.size())
                    std::memcpy(&value, bytes.data() + at, sizeof(value));
                return value;
            };
            auto stringAt = [](const std::vector<unsigned char>& bytes, int offset) {
                if (offset < 0 || static_cast<std::size_t>(offset) >= bytes.size())
                    return std::string();
                return std::string(reinterpret_cast<const char*>(bytes.data() + offset));
            };

            g_opinionAnswer = 37;
            g_opinionCalls = 0;
            int required = 0;
            Check(route(11, 12, nullptr, 0, &required) == 4 && required > 32 + 24,
                  "a null buffer answers 4 and the required size");
            std::vector<unsigned char> bytes(static_cast<std::size_t>(required), 0);
            int written = 0;
            g_opinionCalls = 0;
            unsigned char status = route(11, 12, bytes.data(), required, &written);
            Check(status == 0 && written == required,
                  "the opinion read answers 0 and the full size");
            Check(g_opinionCalls == 1 && g_opinionCharacter == g_worldCharacters[0] &&
                      g_opinionOther == g_worldCharacters[1],
                  "the engine opinion body is called once with (this, other)");
            Check(intAt(bytes, 0) == 1 && intAt(bytes, 4) == 32 && intAt(bytes, 8) == 11 &&
                      intAt(bytes, 12) == 12 && intAt(bytes, 16) == 37 &&
                      intAt(bytes, 20) == 2 && intAt(bytes, 24) == 32,
                  "header: version 1, 32 bytes, ids 11/12, opinion 37, two rows at offset 32");
            Check(stringAt(bytes, intAt(bytes, 32)) == "training_yard_pos" &&
                      intAt(bytes, 36) == 20 && intAt(bytes, 40) == 1,
                  "the 17-byte heap-form row reads its name, value and count");
            Check(stringAt(bytes, intAt(bytes, 44)) == "library_pos" &&
                      intAt(bytes, 48) == 5 && intAt(bytes, 52) == 2,
                  "the inline-form row reads its name, value and count");
            Check(bytes.size() == static_cast<std::size_t>(required) &&
                      intAt(bytes, 32) == 32 + 24 &&
                      intAt(bytes, 44) == 32 + 24 + 18,
                  "the row strings follow the 32-byte header and two 12-byte records");

            g_opinionAnswer = -12;
            g_opinionCalls = 0;
            required = 0;
            Check(route(11, 14, nullptr, 0, &required) == 4 && required == 32,
                  "an absent pair needs the 32-byte header only");
            std::vector<unsigned char> empty(32, 0);
            written = 0;
            g_opinionCalls = 0;
            Check(route(11, 14, empty.data(), 32, &written) == 0 && written == 32 &&
                      intAt(empty, 16) == -12 && intAt(empty, 20) == 0 &&
                      intAt(empty, 24) == -1,
                  "an absent pair answers the opinion with no modifiers and modifiersOffset -1");
            Check(g_opinionCalls == 1, "the negative opinion still calls the body once");

            g_worldCell = nullptr;
            Check(route(11, 12, nullptr, 0, &required) == 1,
                  "a missing world cell answers launcher");
            g_worldCell = g_world;
            g_idlerCell = nullptr;
            Check(route(11, 12, nullptr, 0, &required) == 2,
                  "a world with no session idler answers mainMenu");
            g_idlerCell = &idlerToken;
            Check(route(0, 12, nullptr, 0, &required) == 6, "a zero character id answers 6");
            Check(route(11, 0, nullptr, 0, &required) == 7, "a zero other id answers 7");
            Check(route(99, 12, nullptr, 0, &required) == 6,
                  "an unknown character id answers 6");
            Check(route(11, 99, nullptr, 0, &required) == 7, "an unknown other id answers 7");

            g_worldCell = savedWorldCell;
            g_idlerCell = savedIdlerCell;
            for (int index = 0; index < kStandInWorldCharacterCount; ++index)
                std::memcpy(g_worldCharacters[index], savedCharacters[index], 0x1F0);
            g_opinionAnswer = 0;
        }
    }
}

}  // namespace ck2net_test
