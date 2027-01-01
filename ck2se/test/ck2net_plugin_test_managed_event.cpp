// the immediate, mean-time-to-happen, a building, and a preserved id.
#include "ck2net_plugin_test_managed_host.h"

namespace ck2net_test {

namespace {
int g_optionStatementRuns = 0;
void __cdecl OptionStatementBody(void* scope, void* value, void* state) {
    (void)scope;
    (void)value;
    (void)state;
    ++g_optionStatementRuns;
}
void* OptionStatementChildAt(void* owner, int index) {
    auto** begin = *reinterpret_cast<void***>(static_cast<unsigned char*>(owner) + 0x10);
    return begin != nullptr ? begin[index] : nullptr;
}
}  // namespace

void ManagedHost::Teardown() {
    std::printf("\n[event: mean_time_to_happen bucket and modifier entries]\n");

    *reinterpret_cast<void**>(g_eventManagerStorage + 0xD8) = nullptr;
    *reinterpret_cast<void**>(g_eventManagerStorage + 0xE0) = nullptr;
    *reinterpret_cast<void**>(g_eventManagerStorage + 0xE8) = nullptr;
    g_eventIndexBuildCalls = 0;
    g_testEventAvailable = 1;
    g_testCourtiersMtthEvents = 1;

    {
        // The gated free path unlinks the event from manager+0xD8 before destroying
        // it, so EventShutdown cannot walk a freed object and destroy it a second time.
        void* gated = ::operator new(0x2C8);
        Check(gated != nullptr, "the gated-free fixture allocates one event");
        if (gated != nullptr) {
            StandInEventCtor(gated);
            void* value = gated;
            TestPushBack(g_eventManagerStorage + 0xD8, &value);
            Check(EventVectorCount() == 1 && EventVectorAt(0) == gated,
                  "the gated event is in the manager's owning vector before the build");
            const int destroysBeforeGatedFree = g_eventDestroys;
            const int freesBeforeGatedFree = g_eventFrees;
            g_testCourtiersMtthEvents = 0;
            StandInEventIndexBuild(g_eventManagerStorage);
            Check(EventVectorCount() == 0,
                  "the gated free unlinks the event from manager+0xD8 before destroying it");
            Check(g_eventDestroys == destroysBeforeGatedFree + 1 &&
                      g_eventFrees == freesBeforeGatedFree + 1,
                  "the gated event was destroyed and freed exactly once");
            const int destroysAfterGatedFree = g_eventDestroys;
            const int freesAfterGatedFree = g_eventFrees;
            StandInEventIndexBuild(g_eventManagerStorage);
            Check(g_eventDestroys == destroysAfterGatedFree &&
                      g_eventFrees == freesAfterGatedFree,
                  "a second build does not destroy the unlinked event again");
            g_testCourtiersMtthEvents = 1;
            g_eventIndexBuildCalls = 0;
        }
    }

    const int beforeMtth = eventCount();
    Check(registerEventWithTime("mtthmod", "mtth_tax_event", "mtth_tax_title", "mtth_tax_desc",
                                "mtth_tax_ok", 1, 30) == 1,
          "an event with mean_time_to_happen is registered and its fields set");
    Check(eventCount() == beforeMtth + 1, "the MTTH event is one record");
    const int mtthIndex = eventCount() - 1;
    Check(eventTriggeredOnly(mtthIndex) == 0,
          "is_triggered_only is cleared at +0x2C1 bit0: the MTTH selector skips that view");
    Check(eventTimeBlockLive(mtthIndex) == 1, "the time-block flag is set at +0x2C0 bit0");
    Check(eventTimeDays(mtthIndex) == 30,
          "the base day count is at +0x1F0 (the embedded modifier's +0x88)");
    Check(eventIndexDirty() == 1, "the registration marks the index dirty");

    Check(rebuildEventIndex() == 1, "the rebuild with no build yet takes the insert path");
    Check(g_eventIndexBuildCalls == 0, "the builder is not called before a world exists");
    Check(eventIndexDirty() == 0, "the rebuild clears the dirty flag");
    Check(BucketCount(0x40) == 1 && BucketAt(0x40, 0) == eventObject(mtthIndex),
          "the MTTH event is in the +0x40 bucket the daily character tick reads");
    Check(BucketCount(0x88) == 0, "and it is not in the triggered-only view");

    Check(registerEventWithTime("mtthmod", "late_mtth_event", "late_mtth_title",
                                "late_mtth_desc", "late_mtth_ok", 1, 45) == 1,
          "an MTTH event registered after a build");
    const int lateIndex = eventCount() - 1;
    Check(rebuildEventIndex() == 1, "the rebuild with a build already present");
    Check(g_eventIndexBuildCalls == 1,
          "the builder is reached through the CK2AL-resolved id when a world exists");
    Check(BucketCount(0x40) == 2 && BucketAt(0x40, 0) == eventObject(mtthIndex) &&
              BucketAt(0x40, 1) == eventObject(lateIndex),
          "both MTTH events are in +0x40, one copy each");
    Check(eventTimeDays(lateIndex) == 45, "the late base is the one the definition declared");

    g_testEventAvailable = 0;
    Check(registerEventWithTime("mtthmod", "gated_mtth_event", "gated_mtth_title",
                                "gated_mtth_desc", "gated_mtth_ok", 1, 60) == 1,
          "an MTTH event registers even when the DLC gate will skip it");
    const int gatedIndex = eventCount() - 1;
    g_pluginLog.clear();
    {
        const std::size_t views[] = {0x28, 0x40, 0x58, 0x70, 0x88, 0xA0};
        for (std::size_t offset : views) {
            auto** vector = reinterpret_cast<void***>(g_eventManagerStorage + offset);
            vector[1] = vector[0];
        }
    }
    Check(rebuildEventIndex() == 1, "the insert path with the gate closed");
    bool gatedInserted = false;
    for (int index = 0; index < BucketCount(0x40); ++index) {
        if (BucketAt(0x40, index) == eventObject(gatedIndex)) gatedInserted = true;
    }
    Check(!gatedInserted, "the gated event is not in +0x40");
    Check(PluginLogged("availability gate"), "the skip names the engine's DLC gate");
    g_testEventAvailable = 1;

    g_testCourtiersMtthEvents = 0;
    g_pluginLog.clear();
    const int defineBefore = eventCount();
    Check(registerEventWithTime("mtthmod", "define0_mtth_event", "define0_mtth_title",
                                "define0_mtth_desc", "define0_mtth_ok", 1, 30) == 0,
          "MTTH is refused when COURTIERS_MTTTH_EVENTS is 0");
    Check(PluginLogged("COURTIERS_MTTTH_EVENTS is 0"), "the refusal names the define");
    Check(eventCount() == defineBefore + 1 && eventTriggeredOnly(eventCount() - 1) == 1,
          "the refused event stays triggered-only, never dangling");
    g_testCourtiersMtthEvents = 1;

    g_pluginLog.clear();
    const int zeroBefore = eventCount();
    Check(registerEventWithTime("mtthmod", "zero_mtth_event", "zero_mtth_title",
                                "zero_mtth_desc", "zero_mtth_ok", 1, 0) == 0,
          "a mean_time_to_happen with no days is refused");
    Check(PluginLogged("mean_time_to_happen with no days"), "the refusal names the empty block");
    Check(eventCount() == zeroBefore + 1 && eventTriggeredOnly(eventCount() - 1) == 1,
          "the refused event stays triggered-only, never half-bucketed");

    g_pluginLog.clear();
    Check(registerEventWithTime("mtthmod", "weight_tax_event", "weight_tax_title",
                                "weight_tax_desc", "weight_tax_ok", 2, 30) == 0,
          "weight_multiplier is refused by the native entry");
    Check(PluginLogged("is not mean_time_to_happen"), "the refusal names the unsupported kind");

    g_pluginLog.clear();
    Check(registerEventWithModifiers("mtthmod", "modifier_mtth_event", "modifier_mtth_title",
                                     "modifier_mtth_desc", "modifier_mtth_ok", 240, 500, 1,
                                     1500) == 1,
          "an MTTH event with two modifier entries is registered");
    const int modifierIndex = eventCount() - 1;
    void* modifierEvent = eventObject(modifierIndex);
    Check(modifierEvent != nullptr && VectorCountAt(modifierEvent, 0x168 + 0x10) == 2,
          "the embedded block owns two 0x68 modifier entries");
    if (modifierEvent != nullptr && VectorCountAt(modifierEvent, 0x168 + 0x10) == 2) {
        auto** entries = *reinterpret_cast<void***>(
            static_cast<unsigned char*>(modifierEvent) + 0x168 + 0x10);
        Check(*reinterpret_cast<int*>(static_cast<unsigned char*>(entries[0]) + 0x60) == 500 &&
                  *reinterpret_cast<int*>(static_cast<unsigned char*>(entries[1]) + 0x60) == 1500,
              "the two entries carry different factors at +0x60 (500 = 0.5x, 1500 = 1.5x)");
        unsigned char context[0x108] = {};
        const int callsBefore = mtthTriggerCalls();
        setMtthTriggerAnswer(1);
        const int withTrigger = StandInMtthEvaluate(
            static_cast<unsigned char*>(modifierEvent) + 0x168, context, 10);
        setMtthTriggerAnswer(0);
        const int withoutTrigger = StandInMtthEvaluate(
            static_cast<unsigned char*>(modifierEvent) + 0x168, context, 10);
        Check(mtthTriggerCalls() > callsBefore,
              "the stand-in evaluator called the entry's trigger");
        Check(withTrigger == 55555 && withoutTrigger == 27777,
              "the conditional 0.5x applies only when its trigger passes; the 1.5x always does");

        void* realEvaluate = nullptr;
        std::uintptr_t realTrigger = 0;
        std::uintptr_t realApply = 0;
        if (g_skipImage) {
            std::printf("  SKIP  the engine's own evaluator was not driven: --skip-image\n");
        } else if (!g_imageGateFailure.empty()) {
            char line[320];
            std::snprintf(line, sizeof(line),
                          "the engine's own evaluator was not driven: image gate failed (%s)",
                          g_imageGateFailure.c_str());
            Check(false, line);
        } else {
            std::string realReason;
            if (BuildRealMtthEvaluator(&realEvaluate, &realTrigger, &realApply, realReason)) {
                const std::uintptr_t savedTrigger = g_mtthEntryVtable[6];
                const std::uintptr_t savedApply = g_mtthEntryVtable[20];
                g_mtthEntryVtable[6] = realTrigger;
                g_mtthEntryVtable[20] = realApply;
                auto real = reinterpret_cast<int(__cdecl*)(void*, void*, int)>(realEvaluate);
                setMtthTriggerAnswer(1);
                const int realWith = real(static_cast<unsigned char*>(modifierEvent) + 0x168,
                                          context, 10);
                setMtthTriggerAnswer(0);
                const int realWithout = real(static_cast<unsigned char*>(modifierEvent) + 0x168,
                                             context, 10);
                g_mtthEntryVtable[6] = savedTrigger;
                g_mtthEntryVtable[20] = savedApply;
                Check(realWith == withTrigger && realWithout == withoutTrigger,
                      "the engine's own evaluator (CK2AL 14880) gives the same two thresholds");
            } else {
                char line[320];
                std::snprintf(line, sizeof(line),
                              "the engine's own evaluator was not driven: %s",
                              realReason.c_str());
                Check(false, line);
            }
        }
    }

    if (void* page = RealMtthCodePage()) {
        auto* bytes = static_cast<unsigned char*>(page);
        bytes[kRealMtthCodeSize - 1] = 0x5A;
        std::string boundReason;
        void* refused = CopyImageFunction(ManifestAddress(14880), 0x40,
                                          kRealMtthCodeSize - 0x10, boundReason);
        Check(refused == nullptr && boundReason.find("does not fit") != std::string::npos,
              "a copy that would overrun the 0x1000 page is refused with a named reason");
        Check(bytes[kRealMtthCodeSize - 1] == 0x5A,
              "and the refused copy wrote nothing");
    } else {
        Check(false, "the RWX page for the real evaluator could not be allocated");
    }

    Check(eventShutdown() == 7, "the MTTH fixture events are torn down");

    std::printf("\n[event: is_triggered_only, the author's bit]\n");
    if (setEventTriggeredOnly != nullptr && clearEventIndexDirty != nullptr) {
        {
            const std::size_t views[] = {0x28, 0x40, 0x58, 0x70, 0x88, 0xA0};
            for (std::size_t offset : views) {
                auto** vector = reinterpret_cast<void***>(g_eventManagerStorage + offset);
                vector[1] = vector[0];
            }
        }
        g_eventIndexBuildCalls = 0;
        g_testEventAvailable = 1;
        g_testCourtiersMtthEvents = 1;

        Check(registerEvent("triggeredmod", "pulse_false_event", "pulse_false_title",
                            "pulse_false_desc", "pulse_false_ok") == 1,
              "a plain event is registered with the builder's own bit");
        const int pulseIndex = eventCount() - 1;
        Check(eventTriggeredOnly(pulseIndex) == 1,
              "the build still sets is_triggered_only before the author's value arrives");
        // The MTTH event above left the flag set; drop it so the dirt asserted below can only be the clear's.
        Check(clearEventIndexDirty() == 1 && eventIndexDirty() == 0,
              "the index flag is clear before the author's false (it was 1, the MTTH event's)");
        g_pluginLog.clear();
        Check(setEventTriggeredOnly("triggeredmod", "pulse_false_event", 0) == 1,
              "is_triggered_only = false from the definition is accepted");
        Check(eventTriggeredOnly(pulseIndex) == 0, "the author's false clears +0x2C1 bit0");
        Check(eventIndexDirty() == 1, "and that clear is what marks the index dirty: 0 before, 1 after");

        const int timedBefore = eventCount();
        Check(registerEventWithTime("triggeredmod", "pt_timed_event", "pt_timed_title",
                                    "pt_timed_desc", "pt_timed_ok", 1, 30) == 1,
              "an MTTH event with the property unset is registered");
        const int timedIndex = eventCount() - 1;
        Check(eventCount() == timedBefore + 1 && eventTriggeredOnly(timedIndex) == 0,
              "unset: the MTTH still derives is_triggered_only = no, as before");
        g_pluginLog.clear();
        Check(setEventTriggeredOnly("triggeredmod", "pt_timed_event", 1) == 1,
              "is_triggered_only = true beside a mean_time_to_happen is honoured");
        Check(eventTriggeredOnly(timedIndex) == 1 && eventTimeBlockLive(timedIndex) == 1 &&
                  eventTimeDays(timedIndex) == 30,
              "the bit is set and the time block keeps its 30-day base");
        Check(PluginLogged("should always come before") && PluginLogged("never offers"),
              "the one line names the engine's own order warning and the bucket that makes the MTTH inert");

        g_pluginLog.clear();
        Check(registerEventWithTime("triggeredmod", "pt_pool_event", "pt_pool_title",
                                    "pt_pool_desc", "pt_pool_ok", 1, 45) == 1,
              "an MTTH event that never mentions the property is registered");
        const int poolIndex = eventCount() - 1;
        Check(eventTriggeredOnly(poolIndex) == 0,
              "unset: the definition says nothing, so the MTTH keeps the event in the pool");

        const int keepBefore = eventCount();
        Check(registerEvent("triggeredmod", "pt_keep_event", "pt_keep_title", "pt_keep_desc",
                            "pt_keep_ok") == 1,
              "a second plain event is registered");
        const int keepIndex = eventCount() - 1;
        g_testCourtiersMtthEvents = 0;
        Check(setEventTriggeredOnly("triggeredmod", "pt_keep_event", 0) == 0,
              "clearing is_triggered_only is refused while COURTIERS_MTTTH_EVENTS is 0");
        Check(PluginLogged("COURTIERS_MTTTH_EVENTS is 0"),
              "the refusal names the define the engine's builder frees on");
        Check(eventCount() == keepBefore + 1 && eventTriggeredOnly(keepIndex) == 1,
              "the refused event stays triggered-only, never pool-eligible");
        g_testCourtiersMtthEvents = 1;

        g_pluginLog.clear();
        Check(setEventTriggeredOnly("triggeredmod", "pt_keep_event", 2) == 0 &&
                  PluginLogged("neither 0 nor 1"),
              "a value other than 0 or 1 is refused");
        Check(setEventTriggeredOnly("triggeredmod", "pt_absent_event", 1) == 0 &&
                  PluginLogged("before it is registered"),
              "an unknown event is refused");

        Check(rebuildEventIndex() == 1, "the rebuild after the bit moves");
        Check(g_eventIndexBuildCalls == 0, "no build exists, so the insert path runs");
        Check(BucketCount(0x40) == 2 && BucketAt(0x40, 0) == eventObject(pulseIndex) &&
                  BucketAt(0x40, 1) == eventObject(poolIndex),
              "the fire path's bucket read (ck2net_event_fire.cpp:23) files the cleared event in "
              "+0x40, beside the unset MTTH one");
        Check(BucketCount(0x88) == 2 && BucketAt(0x88, 0) == eventObject(timedIndex) &&
                  BucketAt(0x88, 1) == eventObject(keepIndex),
              "the triggered-only view holds the author's yes and the refused clear, one copy each");

        Check(eventShutdown() == 4, "the is_triggered_only fixture events are torn down");
    } else {
        Check(false, "the is_triggered_only seams are missing");
    }

    std::printf("\n[building: ca_library registered, both clauses at the parser's slots]\n");
    if (registerBuilding != nullptr && applyContent != nullptr && buildingObject != nullptr &&
        buildingClauseCount != nullptr && buildingClauseAt != nullptr &&
        buildingClauseClass != nullptr && buildingShutdown != nullptr &&
        contextLink != nullptr && scopeLinkEntry != nullptr && provinceTechEntry != nullptr &&
        setScopeContext != nullptr &&
        setContentRegistry != nullptr && setContentKinds != nullptr &&
        declareContent != nullptr && setDefinitionClause != nullptr &&
        applyPendingClauses != nullptr && clearPending != nullptr) {
        g_seamFrom = contextLink;
        g_seamScopeLink = scopeLinkEntry;
        g_seamProvinceTech = provinceTechEntry;
        void* savedWorldCell = g_worldCell;
        BuildProvinceTechStandIn();
        g_pluginLog.clear();
        Check(provinceTechEntry(42, "TECH_TEMPLE_CONSTRUCTION") == -1 &&
                  PluginLogged("is not a technology in this build"),
              "a technology the build does not define refuses by name - TECH_TEMPLE_CONSTRUCTION "
              "is commented out of common/technology.txt, so the level is not read");
        Check(provinceTechEntry(43, "TECH_CONSTRUCTION") == -1,
              "an id past the world's province table end refuses before reading a record");
        Check(provinceTechEntry(42, "") == -1,
              "an empty technology name refuses before the scan");
        if (setContentRegistry != nullptr) setContentRegistry(BuildingRegistrySlot());
        setScopeContext(nullptr);
        const int constructsBefore = g_buildingConstructs;
        const int clauseLiveBefore = clauseLive();

        ck2net::content::DeclaredField fields[14] = {};
        int fieldCount = 0;
        auto addField = [&fields, &fieldCount](const char* script,
                                               ck2net::Ck2NetValueType type,
                                               std::int64_t stored) {
            fields[fieldCount].field = script;
            fields[fieldCount].type = static_cast<std::uint32_t>(type);
            fields[fieldCount].integer = stored;
            ++fieldCount;
        };
        auto addFloatField = [&fields, &fieldCount](const char* script, float scriptValue) {
            std::int32_t bits = 0;
            std::memcpy(&bits, &scriptValue, sizeof(bits));
            fields[fieldCount].field = script;
            fields[fieldCount].type =
                static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Float);
            fields[fieldCount].integer = bits;
            ++fieldCount;
        };
        addField("holding_type", ck2net::Ck2NetValueType::Enum, 1);         // castle -> City
        addField("gold_cost", ck2net::Ck2NetValueType::Int32, 350 * 1000);  // .txt: 350
        addField("build_time", ck2net::Ck2NetValueType::Int32, 1100);       // .txt: 1100 days
        addField("extra_tech_building_start", ck2net::Ck2NetValueType::Int32, 100 * 1000);
        addField("add_number_to_name", ck2net::Ck2NetValueType::Bool, 0);   // .txt: no
        addField("liege_piety", ck2net::Ck2NetValueType::Int32, 250);       // .txt: 0.25
        addField("economy_techpoints", ck2net::Ck2NetValueType::Int32, 20); // .txt: 0.02
        addField("military_techpoints", ck2net::Ck2NetValueType::Int32, 10);// .txt: 0.01
        addField("culture_techpoints", ck2net::Ck2NetValueType::Int32, 50); // .txt: 0.05
        addField("ai_creation_factor", ck2net::Ck2NetValueType::Int32, 90); // .txt: 90, plain
        addFloatField("monthly_character_piety", -0.1f);      // .txt: -0.1 -> -100
        addFloatField("tech_growth_modifier_culture", 0.1f);  // .txt: 0.1 -> 100
        addFloatField("ambitious_opinion", 0.5f);     // script-defined name, no built-in slot
        const char* longDesc = "ca_library_description_longer_than_15_bytes";
        fields[fieldCount].field = "desc";
        fields[fieldCount].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::String);
        fields[fieldCount].text = longDesc;
        ++fieldCount;

        g_pluginLog.clear();
        g_buildingPotentialCalls = 0;
        g_buildingTriggerCalls = 0;
        const int firstRegistration =
            registerBuilding("testmod", "ca_library", 100, fields, fieldCount,
                             reinterpret_cast<void*>(&TestBuildingPotentialBody),
                             reinterpret_cast<void*>(&g_buildingPotentialAnswer),
                             reinterpret_cast<void*>(&TestBuildingTriggerBody),
                             reinterpret_cast<void*>(&g_buildingTriggerAnswer));
        Check(firstRegistration == 1,
              "ca_library is recorded with its numbers and both bodies");
        Check(g_buildingPotentialCalls == 0 && g_buildingTriggerCalls == 0,
              "no body runs at registration: they are clauses, not calls");
        Check(PluginLogged("recorded for the append window") &&
                  PluginLogged("potential yes, trigger yes"),
              "the record line names both bodies");
        Check(!PluginLogged("field 'ai_creation_factor' is recorded in the bag"),
              "ai_creation_factor has a row now (the engine's parser stores it), so it is "
              "handed to the applier instead of reported as rowless");
        Check(PluginLogged("field 'ambitious_opinion' is recorded in the bag but the content "
                           "table has no row and the modifier block has no slot this build can "
                           "place"),
              "a script-defined name this build cannot place is refused by name - ambitious_opinion");
        Check(!PluginLogged("field 'monthly_character_piety' is recorded in the bag") &&
                  !PluginLogged("field 'tech_growth_modifier_culture' is recorded in the bag") &&
                  !PluginLogged("field 'martial' is recorded in the bag"),
              "the keys the block table carries are not reported as rowless fields");
        Check(!PluginLogged("field 'gold_cost' is recorded in the bag"),
              "gold_cost has a row now, so it is handed to the applier instead of reported");

        ck2net::content::DeclaredField modifierFields[4] = {};
        auto addModifierFloat = [&modifierFields](int index, const char* script, float value) {
            std::int32_t bits = 0;
            std::memcpy(&bits, &value, sizeof(bits));
            modifierFields[index].field = script;
            modifierFields[index].type =
                static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Float);
            modifierFields[index].integer = bits;
        };
        addModifierFloat(0, "monthly_character_piety", 0.25f);        // .txt: 0.25 -> 250
        addModifierFloat(1, "tech_growth_modifier_culture", -0.5f);   // .txt: -0.5 -> -500
        addModifierFloat(2, "martial", 2.0f);                         // slot 85 -> 2000
        addModifierFloat(3, "afghan_opinion", 0.5f);                  // script-defined name, no slot
        const ck2net::Ck2NetKindDesc* contentKinds[2] = {
            &ck2net::content::building::kKind, &g_standInEventModifierKind};
        Check(setContentKinds != nullptr && setContentKinds(contentKinds, 2) == 2,
              "the applier answers for the generated table plus the event_modifier stand-in");
        Check(declareContent != nullptr &&
                  declareContent("event_modifier", "testmod", "wm_steward_skill", 0, 0,
                                 modifierFields, 4) == 1,
              "an event_modifier with modifier keys is recorded - not refused whole");
        Check(PluginLogged("event_modifier 'wm_steward_skill' (mod 'testmod'): modifier "
                           "key 'afghan_opinion' is recorded in the bag but the modifier "
                           "block has no slot this build can place - not written to the engine "
                           "object"),
              "a script-defined name this build cannot place is refused by name, naming the kind "
              "and the definition");

        Check(applyContent() == 1, "the append window applies the one recorded building");
        Check(PluginLogged("content append: 2 kind(s) from 2 declaration(s)") &&
                  !PluginLogged("faulted"),
              "the append completed both kinds and logged its applied-kind line (no fault abort)");
        setContentKinds(nullptr, 0);
        void* building = buildingObject("ca_library");
        Check(building != nullptr, "the registry answers ca_library after the append");
        Check(g_buildingConstructs == constructsBefore + 1,
              "the building kind's ctor ran once for it");
        Check(g_buildingPrepares == 1 && g_buildingFinalises == 1,
              "prepare and the per-object finaliser ran once, in that order");

        if (building != nullptr) {
            auto* stored = static_cast<unsigned char*>(building);
            const char* descText = MsStringText(stored + 0x440);
            std::uint64_t descSize = 0;
            std::memcpy(&descSize, stored + 0x450, sizeof(descSize));
            Check(std::strlen(longDesc) > 15 && std::strcmp(descText, longDesc) == 0 &&
                      descSize == std::strlen(longDesc),
                  "building desc at +0x440 is the full string and size, past the SSO buffer "
                  "(0x140189DF0#L79-L81)");
            auto readInt = [stored](std::size_t offset) {
                std::int32_t value = 0;
                std::memcpy(&value, stored + offset, sizeof(value));
                return value;
            };
            Check(readInt(0x46c) == 350 * 1000,
                  "gold_cost at +0x46c is 350000: the .txt's 350 in the parser's x1000 store "
                  "(read as the cost by 0x14018AD90#L136 and as 'free' by 0x1409FC8B0#L76)");
            Check(readInt(0x478) == 1100,
                  "build_time at +0x478 is 1100 days - a plain int, the store FUN_1401561c0 "
                  "makes (read by 0x14018B0B0#L202)");
            Check(readInt(0x670) == 100 * 1000,
                  "extra_tech_building_start at +0x670 is 100000: the .txt's 100 x1000 (read "
                  "as the tech a holding needs by 0x1409FC8B0#L111)");
            Check(stored[0x775] == 0,
                  "add_number_to_name at +0x775 is 0: the .txt's 'no' over the ctor's 1 (read "
                  "by the finaliser 0x14018A4D0#L297)");
            Check(readInt(0x790) == 250,
                  "liege_piety at +0x790 is 250: the .txt's 0.25 x1000 (accumulated by "
                  "0x1409FD020#L285-L286)");
            Check(readInt(0x79c) == 10 && readInt(0x7a0) == 20 && readInt(0x7a4) == 50,
                  "military/economy/culture_techpoints at +0x79c/+0x7a0/+0x7a4 are 10/20/50: "
                  "0.01/0.02/0.05 x1000 (accumulated by 0x1409FD020#L290-L293)");
            Check(readInt(0x28 + 4 * 160) == 0 && readInt(0x28 + 4 * 161) == 0 &&
                      readInt(0x28 + 4 * 162) == 0,
                  "military/economy/culture_techpoints are also built-in block slots "
                  "160/161/162; the building's own descriptor fields win, so the block slots "
                  "stay 0");
            Check(readInt(0x778) == 90,
                  "ai_creation_factor at +0x778 is 90 as written: FUN_1401561c0 stores the "
                  "parser's integer without the x1000 scale (0x140189DF0#L74-L76)");

            Check(readInt(0x28 + 4 * 42) == -100,
                  "monthly_character_piety at +0xd0 (block +0x28 + 4*42) is -100: the .txt's "
                  "-0.1 in the parser's x1000 store - slot 0x2a, 0x140866BB0#L394");
            Check(readInt(0x28 + 4 * 37) == 100,
                  "tech_growth_modifier_culture at +0xbc (block +0x28 + 4*37) is 100: the .txt's "
                  "0.1 x1000 - slot 0x25, 0x140866BB0#L357");
            Check(readInt(0x28 + 4 * 85) == 0,
                  "martial is not written: block slot 85 is still the ctor's 0 - the refusal is "
                  "a line naming the field, not a guessed slot");
            Check(stored[0x391] == 0,
                  "the block's +0x391 is cleared beside the store, the byte the parser clears "
                  "(0x14086D420#L77) and the holding's accumulation tests (0x14086F6E0#L28)");

            alignas(16) unsigned char holdingBlock[0x394] = {};
            auto accumulate = [](unsigned char* into, const unsigned char* from) {
                if (from[0x391] != 0) return false;
                for (int slot = 0; slot < 191; ++slot) {
                    std::int32_t value = 0;
                    std::memcpy(&value, from + 0x28 + slot * 4, sizeof(value));
                    auto* target = into + 0x28 + slot * 4;
                    std::int32_t sum = 0;
                    std::memcpy(&sum, target, sizeof(sum));
                    sum += value;
                    std::memcpy(target, &sum, sizeof(sum));
                }
                return true;
            };
            auto holdingSlot = [&holdingBlock](int slot) {
                std::int32_t value = 0;
                std::memcpy(&value, holdingBlock + 0x28 + slot * 4, sizeof(value));
                return value;
            };
            Check(accumulate(holdingBlock, stored),
                  "the holding's accumulation takes the block: its +0x391 is 0");
            Check(holdingSlot(42) == -100 && holdingSlot(37) == 100,
                  "and slot 42 lands at -100 and slot 37 at 100 in the holding's own block: "
                  "the building's piety and culture growth are where the accumulation reads");
            stored[0x391] = 1;
            Check(!accumulate(holdingBlock, stored) && holdingSlot(42) == -100,
                  "a block whose +0x391 is still the ctor's 1 is skipped whole - which is why "
                  "the write clears it");
            stored[0x391] = 0;

            Check(buildingClauseClass(building, 1) != nullptr &&
                      buildingClauseClass(building, 0) != nullptr,
                  "both clause slots carry a class: +0x4F0 (potential) and +0x490 (trigger)");
            Check(buildingClauseCount(building, 1) == 1,
                  "the potential clause owns exactly one child - the managed body");
            Check(buildingClauseCount(building, 0) == 1,
                  "the trigger clause owns exactly one child - the managed body");
            void* potentialClause = buildingClauseAt(building, 1, 0);
            void* triggerClause = buildingClauseAt(building, 0, 0);
            Check(potentialClause != nullptr && triggerClause != nullptr &&
                      potentialClause != triggerClause,
                  "the two children are two distinct clauses");
            Check(PluginLogged("potential body attached at building+0x4f0") &&
                      PluginLogged("trigger body attached at building+0x490"),
                  "each attach line names its slot");

            alignas(16) unsigned char rulerContext[0x108] = {};
            alignas(16) unsigned char titleContext[0x108] = {};
            alignas(16) unsigned char holdingContext[0x108] = {};
            void* ruler = &g_scopeTargetCharacter;
            void* scopeCharacter = &g_scopeTargetObject;
            void* fromfromCharacter = &g_scopeTargetTitle;
            *reinterpret_cast<void**>(holdingContext) = g_scopeVtable;
            *reinterpret_cast<void**>(rulerContext) = g_scopeVtable;
            *reinterpret_cast<void**>(titleContext) = g_scopeVtable;
            *reinterpret_cast<void**>(holdingContext + 0x48) = scopeCharacter;
            *reinterpret_cast<void**>(holdingContext + 0xb8) = rulerContext;
            *reinterpret_cast<void**>(holdingContext + 0xb0) = holdingContext;
            *reinterpret_cast<void**>(holdingContext + 0xc0) = holdingContext;
            *reinterpret_cast<void**>(rulerContext + 0x48) = ruler;
            *reinterpret_cast<void**>(rulerContext + 0xb8) = titleContext;
            *reinterpret_cast<void**>(titleContext + 0x48) = fromfromCharacter;

            auto run = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
                (*reinterpret_cast<void***>(potentialClause))[6]);
            Check(run != nullptr, "the potential clause has an Evaluate entry");
            const unsigned char answer = run(potentialClause, holdingContext);
            Check(g_buildingPotentialCalls == 1, "the potential body ran through slot 6");
            Check(answer == 1, "its answer is the body's own: true");
            Check(g_buildingScopeFrom == ruler,
                  "inside the body, FROM is the stand-in ruler the context carries");
            Check(g_buildingScopeFromfrom == fromfromCharacter &&
                      g_buildingScopeFromfromKind == 1,
                  "and FROMFROM names the second hop's character - the holding's scope");
            Check(g_buildingCapitalHolding == &g_scopeTargetTitle &&
                      g_buildingCapitalHoldingKind == 2,
                  "the body reads the FROM character's capital_holding as a Title via the typed "
                  "link");
            Check(g_buildingProvinceTech == 3,
                  "the body reads province 42's TECH_CONSTRUCTION level 3 through the typed "
                  "province read");
            g_provinceTechMode = false;
            g_worldCell = savedWorldCell;
            Check(g_buildingPotentialScope == scopeCharacter,
                  "the body was handed the context's own character slot, not a copy");

            g_buildingPotentialAnswer = 0;
            Check(run(potentialClause, holdingContext) == 0,
                  "a body that answers false makes the clause false");
            g_buildingPotentialAnswer = 1;

            auto runTrigger = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(
                (*reinterpret_cast<void***>(triggerClause))[6]);
            Check(runTrigger != nullptr && runTrigger(triggerClause, holdingContext) == 1,
                  "the trigger clause runs its own body with the same context");
            Check(g_buildingTriggerCalls == 1 && g_buildingTriggerScope != nullptr,
                  "the trigger body saw the call's scope");

            // The descriptor carries potential/trigger clause rows, so the generic
            // DefinitionClause seam reaches the same blocks the hand attach uses. A clause key
            // sent in the field bag is refused; the generic Attach appends beside the hand
            // child and Replace destroys it too.
            g_pluginLog.clear();
            ck2net::content::DeclaredField clauseAsField{};
            clauseAsField.field = "potential";
            clauseAsField.type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::ClauseTrigger);
            Check(registerBuilding("testmod", "ca_clause_slot", 105, &clauseAsField, 1, nullptr,
                                   nullptr, nullptr, nullptr) == 0 &&
                      PluginLogged("building 'ca_clause_slot' (mod 'testmod') refused: field "
                                   "'potential' is a clause slot; set the clause body instead of "
                                   "a field"),
                  "clause: a clause key sent as a field is refused at registration");

            g_pluginLog.clear();
            int genericState = 31;
            int genericBody = 32;
            int genericBody2 = 33;
            const int genericLive = clauseLive();
            const int genericFrees = clauseFrees();
            Check(setDefinitionClause("building", "testmod", "ca_library", "potential", 0,
                                      &genericBody, &genericState) == 1 &&
                      setDefinitionClause("building", "testmod", "ca_library", "trigger", 0,
                                          &genericBody, &genericState) == 1 &&
                      setDefinitionClause("building", "othermod", "ca_library", "potential", 1,
                                          &genericBody2, &genericState) == 1,
                  "clause: DefinitionClause records both building slots and a replace");
            Check(applyPendingClauses() == 3 && buildingClauseCount(building, 1) == 1 &&
                      buildingClauseCount(building, 0) == 2 &&
                      clauseLive() == genericLive + 1 && clauseFrees() == genericFrees + 2,
                  "clause: attach appends beside the hand child; replace destroys both children "
                  "and installs one");
            Check(PluginLogged("building 'ca_library' (mod 'testmod'): potential trigger clause "
                               "installed in the block at +0x4f0 (mode attach)") &&
                      PluginLogged("building 'ca_library' (mod 'testmod'): trigger trigger clause "
                                   "installed in the block at +0x490 (mode attach)") &&
                      PluginLogged("building 'ca_library' (mod 'othermod'): potential trigger "
                                   "clause installed in the block at +0x4f0 (mode replace)"),
                  "clause: each install names the kind, slot, offset and mode");
        } else {
            Check(false, "the building fixture registered nothing: ca_library is not in the "
                         "registry, so the clause checks cannot run");
        }

        Check(g_eventModifierConstructs == 1 && g_lastEventModifierObject != nullptr,
              "the event_modifier kind's ctor ran once: the declaration was applied, not "
              "refused whole for its martial key");
        if (g_lastEventModifierObject != nullptr) {
            auto* modifierObject = static_cast<unsigned char*>(g_lastEventModifierObject);
            auto readEventModifier = [modifierObject](std::size_t offset) {
                std::int32_t value = 0;
                std::memcpy(&value, modifierObject + offset, sizeof(value));
                return value;
            };
            Check(readEventModifier(0x28 + 4 * 42) == 250,
                  "event_modifier: monthly_character_piety at +0xd0 is 250 - the script's "
                  "0.25 x1000, slot 0x2a (0x140866BB0#L394)");
            Check(readEventModifier(0x28 + 4 * 37) == -500,
                  "event_modifier: tech_growth_modifier_culture at +0xbc is -500 - the "
                  "script's -0.5 x1000, slot 0x25 (0x140866BB0#L357)");
            Check(readEventModifier(0x28 + 4 * 85) == 2000,
                  "event_modifier: martial at +0x17c is 2000 - slot 0x55 (0x140866BB0#L609)");
            Check(modifierObject[0x391] == 0,
                  "event_modifier: the block's +0x391 is cleared beside the store, so the "
                  "values are where the engine's accumulation reads them");
            Check(g_lastBuildingObject != nullptr &&
                      g_lastEventModifierObject != g_lastBuildingObject,
                  "the two kinds' objects are distinct: the stand-in kinds did not answer "
                  "for each other");
        }

        g_pluginLog.clear();
        const int constructsAtDuplicate = g_buildingConstructs;
        Check(registerBuilding("testmod", "ca_library", 101, fields, 1,
                               reinterpret_cast<void*>(&TestBuildingPotentialBody),
                               reinterpret_cast<void*>(&g_buildingPotentialAnswer), nullptr,
                               nullptr) == 0,
              "a second ca_library is refused");
        Check(PluginLogged("is already declared by this build"),
              "the duplicate refusal says the first declaration is this build's");
        Check(applyContent() == 1 && g_buildingConstructs == constructsAtDuplicate,
              "the refused duplicate inserted nothing");

        g_pluginLog.clear();
        Check(registerBuilding("testmod", "ca_chapel", 102, fields, 1,
                               reinterpret_cast<void*>(&TestBuildingPotentialBody),
                               reinterpret_cast<void*>(&g_buildingPotentialAnswer), nullptr,
                               nullptr) == 1,
              "a building with a potential and no trigger is accepted");
        g_pluginLog.clear();
        Check(registerBuilding("testmod", "", 103, fields, 1, nullptr, nullptr, nullptr,
                               nullptr) == 0,
              "a building with no name is refused");
        Check(PluginLogged("without a name"), "the nameless refusal says what is missing");

        g_pluginLog.clear();
        ck2net::content::DeclaredField wrongWire[1] = {};
        wrongWire[0].field = "monthly_character_piety";
        wrongWire[0].type = static_cast<std::uint32_t>(ck2net::Ck2NetValueType::Int32);
        wrongWire[0].integer = -100;
        Check(registerBuilding("testmod", "ca_wrong_wire", 104, wrongWire, 1,
                               reinterpret_cast<void*>(&TestBuildingPotentialBody),
                               reinterpret_cast<void*>(&g_buildingPotentialAnswer), nullptr,
                               nullptr) == 1,
              "a block key of the wrong wire type does not refuse its declaration");
        Check(PluginLogged("modifier key 'monthly_character_piety' arrived with wire type") &&
                  PluginLogged("not written to the block"),
              "a block key arriving as anything but Float is refused by name, and no zero is "
              "written in its place");

        g_pluginLog.clear();
        Check(buildingShutdown() == 3,
              "the shutdown seam destroyed the three attached clauses");
        Check(clauseLive() == clauseLiveBefore,
              "the building's clauses are gone: the clause module is back where it started");
        clearPending();
    } else {
        Check(false, "the building registration seams are exported by the harness build");
    }

    std::printf("\n[option effect statements: nested tooltip wrappers on an option]\n");
    if (setEffectStatements != nullptr) {
        const int statementBefore = eventCount();
        Check(registerEvent("optionstatmod", "statement_option_event", "statement_option_title",
                            "statement_option_desc", "statement_option_ok") == 1,
              "an event with an effect-less option registers for a composed body");
        TestEffectStatementSpec optionSpecs[] = {
            {1, 1, nullptr, nullptr, "option_key"},
            {2, 1, nullptr, nullptr, nullptr},
            {0, 0, reinterpret_cast<void*>(&OptionStatementBody), nullptr, nullptr},
        };
        Check(setEffectStatements("optionstatmod", "statement_option_event", 0, optionSpecs,
                                  3) == 1,
              "a composed option effect body builds");
        void* optionObject = eventOptionAt(statementBefore, 0);
        void* optionCustom = optionObject != nullptr
                                 ? OptionStatementChildAt(
                                       static_cast<unsigned char*>(optionObject) + 0x100, 0)
                                 : nullptr;
        Check(optionObject != nullptr && VectorCountAt(optionObject, 0x110) == 1 &&
                  optionCustom != nullptr &&
                  *static_cast<void**>(optionCustom) == static_cast<void*>(g_customTooltipVtable) &&
                  VectorCountAt(optionCustom, 0x10) == 1,
              "the option block holds one custom_tooltip wrapping one child");
        void* optionHidden =
            optionCustom != nullptr ? OptionStatementChildAt(optionCustom, 0) : nullptr;
        Check(optionHidden != nullptr &&
                  *static_cast<void**>(optionHidden) ==
                      static_cast<void*>(g_hiddenTooltipVtable) &&
                  VectorCountAt(optionHidden, 0x10) == 1 &&
                  OptionStatementChildAt(optionHidden, 0) != nullptr &&
                  *static_cast<void**>(OptionStatementChildAt(optionHidden, 0)) !=
                      static_cast<void*>(g_effectVtable),
              "the option's custom_tooltip holds one hidden_tooltip holding one managed clause");
        Check(eventOptionEffect(statementBefore, 0) == optionCustom,
              "the option slot names the first statement the composed body built");
        if (optionObject != nullptr) {
            unsigned char optionContext[0x108] = {};
            auto* optionBlock = static_cast<unsigned char*>(optionObject) + 0x100;
            auto optionWalker = reinterpret_cast<void(__cdecl*)(void*, void*)>(
                (*reinterpret_cast<void***>(optionBlock))[12]);
            g_optionStatementRuns = 0;
            optionWalker(optionBlock, optionContext);
            Check(g_optionStatementRuns == 1,
                  "the option's click path runs the wrapped statement through both wrappers");
        }
        Check(eventShutdown() == 1, "the option statement fixture event is torn down");
    }

    std::printf("\n[decision teardown: the object and its clauses freed exactly once]\n");

    g_decisionDestroys = 0;
    g_decisionFrees = 0;
    const int registeredDecisions = decisionCount();
    Check(decisionShutdown() == registeredDecisions,
          "the shutdown seam destroyed every registered decision");
    Check(g_decisionDestroys == registeredDecisions,
          "each decision's deleting destructor ran exactly once");
    Check(g_decisionFrees == registeredDecisions,
          "each decision's storage was freed exactly once");
    Check(clauseLive() == 0, "the decisions' clauses are all gone");
    Check(clauseAllocations() == clauseFrees(),
          "every clause this run allocated was freed exactly once");
    Check(decisionShutdown() == 0, "a second shutdown destroys nothing");
    Check(g_decisionDestroys == registeredDecisions &&
              g_decisionFrees == registeredDecisions,
          "the second call did not free a decision again");

    std::printf("\n[event: preserved ids, take-over at a taken ordinal, and record collapse]\n");
    {
        const int ctorsBefore = g_eventCtors;
        const int destroysBefore = g_eventDestroys;
        const int freesBefore = g_eventFrees;
        const int optionCtorsBefore = g_eventOptionCtors;
        const int optionDestroysBefore = g_eventOptionDestroys;
        const int textCtorsBefore = g_eventTextCtors;
        const int textDestroysBefore = g_eventTextDestroys;
        const int pickerCtorsBefore = g_eventPickerCtors;
        const int pickerDestroysBefore = g_eventPickerDestroys;
        const int clauseLiveBefore = clauseLive();
        const int clauseAllocationsBefore = clauseAllocations();
        const int clauseFreesBefore = clauseFrees();
        auto* vector = g_eventManagerStorage + 0x10;
        auto** fields = reinterpret_cast<void***>(vector);
        void** savedBegin = fields[0];
        void** savedEnd = fields[1];
        void** savedCap = fields[2];
        const int savedCounter = eventCounterValue();

        alignas(16) unsigned char parsedEntry[0x28] = {};
        new (parsedEntry) std::string("puer");
        const int parsedBase = savedCounter;
        *reinterpret_cast<std::int32_t*>(parsedEntry + 0x20) = parsedBase;
        g_testEventCounter = savedCounter + 100000;
        void* parsedPointer = parsedEntry;
        void* slots[3] = {parsedPointer, nullptr, nullptr};
        fields[0] = slots;
        fields[1] = slots + 1;
        fields[2] = slots + 3;

        Check(eventNamespace("puer", "puer") == parsedBase,
              "the namespace the script declared answers the base the parse gave it");
        Check(eventCounterValue() == savedCounter + 100000,
              "sharing a parsed namespace takes no second block: the counter did not move");
        Check(PluginLogged("event namespace 'puer' (mod 'puer'): base"),
              "the range line names the namespace and its base");
        Check(PluginLogged("shared with the script's own declaration"),
              "the range line says the base is the script's own");

        const int index = eventCount();
        Check(registerEventAt("puer", "puer", 1000, "puer.1000", "puer.1000_title",
                              "puer.1000_desc", "puer.1000_ok") == 1,
              "an event registered at puer.1000 builds and registers");
        Check(eventCount() == index + 1, "the preserved event is one record");
        Check(eventId(index) == parsedBase + 1000,
              "its numeric id is the namespace's base + the ordinal");
        Check(PluginLogged("registered event 'puer.1000' (mod 'puer') at puer.1000: id"),
              "the registration line names namespace.ordinal, on both sides");
        Check(eventResolves(index) == 1,
              "the engine's own id lookup resolves the number to this object");
        Check(StandInEventLookup(g_eventManagerStorage, parsedBase + 1000) == eventObject(index),
              "the id table's (type 0x3D, id) pair answers the preserved object");
        {
            int picked = -1;
            Check(NamespaceNameForId(parsedBase + 1000, picked) == "puer" && picked == 0,
                  "the engine's id -> namespace walk names the id puer, 1000 into the block");
        }

        void* const survivor = eventObject(index);
        void* const firstDesc = eventDescEntry(index);
        Check(survivor != nullptr && firstDesc != nullptr &&
                  *reinterpret_cast<std::string*>(static_cast<unsigned char*>(firstDesc) + 0x10) ==
                      "puer.1000_desc",
              "the first registration carries its description");

        g_pluginLog.clear();
        const int before = eventCount();
        Check(registerEventAt("puer", "puer", 1000, "puer.1000", "puer.1000_second",
                              "puer.1000_desc_second", "puer.1000_ok_second") == 1,
              "a second registration at puer.1000 overrides it: the later definition wins");
        Check(eventCount() == before, "the override collapses the two records into one");
        Check(eventObject(index) == survivor,
              "the surviving object keeps its address: the manager vector and id map still answer it");
        Check(StandInEventLookup(g_eventManagerStorage, parsedBase + 1000) == survivor &&
                  eventResolves(index) == 1,
              "FindEventById / the engine's id lookup answers the surviving object");
        void* const secondDesc = eventDescEntry(index);
        Check(secondDesc != nullptr && secondDesc != firstDesc,
              "the single record carries the description entry the second build made");
        Check(secondDesc != nullptr &&
                  *reinterpret_cast<std::string*>(static_cast<unsigned char*>(secondDesc) + 0x10) ==
                      "puer.1000_desc_second",
              "the surviving object carries the second description");
        Check(eventOptionCount(index) == 1 && eventOptionText(index, 0) != nullptr &&
                  *reinterpret_cast<const std::string*>(
                      static_cast<const unsigned char*>(eventOptionText(index, 0)) + 0x10) ==
                      "puer.1000_ok_second",
              "and the second option text, not the first");
        Check(PluginLogged("event puer.1000 (mod 'puer') overrides event 'puer.1000' (mod 'puer') "
                           "at id "),
              "the override line names the id and what was replaced");
        Check(!PluginLogged("refused"), "no refusal line is logged for the override");
        g_pluginLog.clear();

        // puer.1000/.1002/.1055 declare no option block at all: hide_window = yes and an
        // immediate is the whole body. The parser leaves +0x150 empty and only warns about a
        // *visible* event with none (0x1406CC5B0#L661-L680, 0x1406C9D50#L53-L66), so the preserved
        // ordinal must accept it and keep optionCount 0 rather than invent an option.
        g_pluginLog.clear();
        const int beforeNoOption = eventCount();
        Check(registerEventAtNoOptions("puer", "puer", 1001, "puer.1001", "", "", 1) == 1,
              "a windowless event with no option registers at its preserved ordinal");
        Check(eventCount() == beforeNoOption + 1, "the no-option event reached the table");
        Check(eventOptionCount(beforeNoOption) == 0, "the record carries optionCount 0");
        Check(VectorCountAt(eventObject(beforeNoOption), 0x150) == 0,
              "and its object's option vector at +0x150 stays empty");
        Check(eventId(beforeNoOption) == parsedBase + 1001,
              "the id is the namespace base plus the preserved ordinal");
        Check(eventHideWindow(beforeNoOption) == 1,
              "hide_window at +0x2C0 is the bit the fire path reads");
        Check(eventResolves(beforeNoOption) == 1,
              "and the engine's own id lookup resolves the number to this object");
        Check(PluginLogged("registered event 'puer.1001' (mod 'puer') at puer.1001: id"),
              "the registration line names the preserved ordinal");
        // The visible half, on the same entry and with the namespace declared, so the refusal can
        // only be the option rule: the game loads this and opens a window with no row to click
        // (0x1406EAA00#L1627-L1674), and the port refuses it as policy.
        g_pluginLog.clear();
        const int beforeVisibleNoOption = eventCount();
        Check(registerEventAtNoOptions("puer", "puer", 1002, "puer.1002", "puer.1002_title",
                                       "puer.1002_desc", 0) == 0,
              "a visible event with no option is refused at its preserved ordinal");
        Check(PluginLogged("opens a window with no options"),
              "the refusal says the window would open with nothing to close it");
        Check(eventCount() == beforeVisibleNoOption, "and it built no record");

        // A desc-less windowless definition over an existing visible id is the
        // take-over branch where both descriptions are null; the survivor ends with an empty
        // +0x108 vector, as a later .txt definition does.
        {
            g_pluginLog.clear();
            Check(registerEventAt("puer", "puer", 1003, "puer.1003", "puer.1003_title",
                                  "puer.1003_desc", "puer.1003_ok") == 1,
                  "a visible event with a description is registered at puer.1003");
            const int descTakeoverIndex = eventCount() - 1;
            void* const descTakeoverSurvivor = eventObject(descTakeoverIndex);
            Check(descTakeoverSurvivor != nullptr &&
                      eventDescEntry(descTakeoverIndex) != nullptr &&
                      VectorCountAt(descTakeoverSurvivor, 0x108) == 1,
                  "the first definition owns its description picker at +0x108");
            const int beforeDescTakeover = eventCount();
            g_pluginLog.clear();
            Check(registerEventAtNoOptions("puer", "puer", 1003, "puer.1003", "puer.1003_title",
                                           "", 1) == 1,
                  "a desc-less windowless event overrides it at the same ordinal");
            Check(eventCount() == beforeDescTakeover,
                  "the desc-less take-over collapses the two records into one");
            Check(eventObject(descTakeoverIndex) == descTakeoverSurvivor &&
                      eventResolves(descTakeoverIndex) == 1,
                  "the surviving object keeps its address and stays the engine's id lookup answer");
            Check(VectorCountAt(descTakeoverSurvivor, 0x108) == 0 &&
                      eventDescEntry(descTakeoverIndex) == nullptr,
                  "the survivor ends with an empty desc vector at +0x108, the engine's outcome");
            Check(!PluginLogged("did not move the description entry"),
                  "the take-over raised no false description alarm for the null pair");
            Check(PluginLogged("overrides event 'puer.1003'"),
                  "the override line names the replaced definition");
        }

        Check(eventNamespace("othermod", "puer") == -1,
              "a second mod asking for puer gets no range");
        Check(PluginLogged("event namespace 'puer' is already declared by mod 'puer'"),
              "the namespace refusal names the owner");

        setEventCopyOver(nullptr);
        {
            alignas(16) unsigned char parsedEvent[0x2C8] = {};
            *reinterpret_cast<void**>(parsedEvent) = g_eventVtableStandIn;
            *reinterpret_cast<std::int32_t*>(parsedEvent + 0x10) = 0x3D;
            *reinterpret_cast<std::int32_t*>(parsedEvent + 0x14) = parsedBase + 2000;
            auto** owning = reinterpret_cast<void***>(g_eventManagerStorage + 0xD8);
            void** saved[3] = {owning[0], owning[1], owning[2]};
            void* withParsed[2] = {eventObject(index), parsedEvent};
            owning[0] = withParsed;
            owning[1] = withParsed + 2;
            owning[2] = withParsed + 2;
            g_pluginLog.clear();
            Check(registerEventAt("puer", "puer", 2000, "puer.2000", "puer.2000_title",
                                  "puer.2000_desc", "puer.2000_ok") == 0,
                  "an id the engine holds is refused when the take-over address is absent");
            Check(PluginLogged("event puer.2000 (mod 'puer') refused: id "),
                  "the engine-table refusal names namespace.ordinal");
            Check(PluginLogged("already resolves in the engine's id table"),
                  "the refusal names the engine's id table");
            Check(PluginLogged("the duplicate take-over did not resolve in this load"),
                  "the refusal names the missing take-over, not a policy against duplicates");
            owning[0] = saved[0];
            owning[1] = saved[1];
            owning[2] = saved[2];
        }
        setEventCopyOver(reinterpret_cast<void*>(&StandInEventCopyOver));

        Check(eventNamespace("latemod", "percas") == savedCounter + 100000,
              "a namespace no script declared takes the next range from the counter");
        Check(eventCounterValue() == savedCounter + 200000,
              "and the counter steps one namespace block, as the parse's arm does");

        {
            const int alphaBase = takeEventBlock("alphamod");
            Check(alphaBase == savedCounter + 200000,
                  "a different mod takes the next block above the namespaces already present");
            Check(registerEvent("alphamod", "alphamod_first", "alphamod_title", "alphamod_desc",
                                "alphamod_ok") == 1,
                  "the first mod files a plain event in its block");
            const int alphaIndex = eventCount() - 1;
            void* const alphaObject = eventObject(alphaIndex);
            Check(eventId(alphaIndex) == alphaBase, "at the block's base");
            Check(eventNamespace("betamod", "alphamod") == alphaBase,
                  "a second mod can share the range the first mod's block opened");
            const int beforeCross = eventCount();
            g_pluginLog.clear();
            Check(registerEventAt("betamod", "alphamod", 0, "alphamod.0", "alphamod.0_title",
                                  "alphamod.0_desc", "alphamod.0_ok") == 1,
                  "a different mod registering the same id overrides it");
            Check(eventCount() == beforeCross,
                  "the cross-mod override collapses to one record");
            Check(eventObject(alphaIndex) == alphaObject &&
                      StandInEventLookup(g_eventManagerStorage, alphaBase) == alphaObject &&
                      eventResolves(alphaIndex) == 1,
                  "the surviving object is still the one the engine's id lookup answers");
            Check(std::strcmp(eventName(alphaIndex), "alphamod.0") == 0 &&
                      std::strcmp(eventSource(alphaIndex), "betamod") == 0 &&
                      eventId(alphaIndex) == alphaBase,
                  "the single record names the new event and the new mod at the same id");
            Check(eventDescEntry(alphaIndex) != nullptr &&
                      *reinterpret_cast<const std::string*>(
                          static_cast<const unsigned char*>(eventDescEntry(alphaIndex)) + 0x10) ==
                          "alphamod.0_desc",
                  "the surviving object carries the second mod's description");
            Check(PluginLogged("event alphamod.0 (mod 'betamod') overrides event 'alphamod_first' "
                               "(mod 'alphamod') at id "),
                  "the override line names both mods and what was replaced");
        }

        g_testEventCounter = savedCounter;
        fields[0] = savedBegin;
        fields[1] = savedEnd;
        fields[2] = savedCap;
        reinterpret_cast<std::string*>(parsedEntry)->~basic_string();

        {
            // The take-over copies the embedded modifier block and the string fields,
            // so an overridden Api-built event drops the old modifiers and border as the engine's
            // copy does.
            g_pluginLog.clear();
            Check(registerEventWithModifiers("overmod", "overmod.old", "overmod_title",
                                             "overmod_desc", "overmod_ok", 30, 500, 0, 1500) == 1,
                  "an MTTH event with two modifiers is built for the take-over fixture");
            const int overrideIndex = eventCount() - 1;
            void* const overrideObject = eventObject(overrideIndex);
            Check(overrideObject != nullptr && VectorCountAt(overrideObject, 0x168 + 0x10) == 2,
                  "the old definition owns two MTTH modifier entries at +0x178");
            Check(setEventVisuals("overmod", "overmod.old", nullptr, "GFX_event_old_border") == 1,
                  "the old definition carries a border string at +0x220");
            Check(*reinterpret_cast<std::string*>(static_cast<unsigned char*>(overrideObject) +
                                                  0x220) == "GFX_event_old_border",
                  "the old border string reads back before the take-over");
            const int overrideBase = eventNamespace("overmod", "overmod");
            Check(overrideBase > 0, "the mod's namespace shares the block its event took");
            const int beforeOverride = eventCount();
            g_pluginLog.clear();
            Check(registerEventAt("overmod", "overmod", 0, "overmod.old", "overmod_title_second",
                                  "overmod_desc_second", "overmod_ok_second") == 1,
                  "a plain definition at the same ordinal overrides the modifier event");
            Check(eventCount() == beforeOverride,
                  "the take-over collapses the two records into one");
            Check(eventObject(eventCount() - 1) == overrideObject,
                  "the surviving object keeps its address");
            Check(VectorCountAt(overrideObject, 0x168 + 0x10) == 0,
                  "the modifier entries vector at +0x178 is copied from the new definition (empty)");
            Check((*reinterpret_cast<std::string*>(static_cast<unsigned char*>(overrideObject) +
                                                   0x220))
                      .empty(),
                  "the border string at +0x220 is moved from the new definition (empty)");
            Check(PluginLogged("overrides event 'overmod.old'"),
                  "the override line names the replaced definition");
        }

        const int records = eventCount();
        g_pluginLog.clear();
        Check(eventShutdown() == records,
              "the override fixtures tear down once per surviving record");
        Check(g_eventDestroys - destroysBefore == g_eventCtors - ctorsBefore,
              "every event built (each replaced shell and each survivor) was destroyed once");
        Check(g_eventFrees - freesBefore == g_eventCtors - ctorsBefore,
              "and its storage freed once - no double free");
        Check(g_eventOptionDestroys - optionDestroysBefore ==
                  g_eventOptionCtors - optionCtorsBefore,
              "every option object built was destroyed once");
        Check(g_eventTextDestroys - textDestroysBefore == g_eventTextCtors - textCtorsBefore,
              "every option text entry built was destroyed once");
        Check(g_eventPickerDestroys - pickerDestroysBefore ==
                  g_eventPickerCtors - pickerCtorsBefore,
              "every title/description picker built was destroyed once");
        Check(clauseLive() == clauseLiveBefore &&
                  clauseAllocations() - clauseAllocationsBefore ==
                      clauseFrees() - clauseFreesBefore,
              "the run-wide clause balance stays unbroken");
        const int destroysAfterShutdown = g_eventDestroys;
        const int freesAfterShutdown = g_eventFrees;
        Check(eventShutdown() == 0, "a second shutdown destroys nothing");
        Check(g_eventDestroys == destroysAfterShutdown && g_eventFrees == freesAfterShutdown,
              "and frees nothing again: no double free");

        {
            Check(plantScriptEvent("puer", 2001, 0) == 1,
                  "a parsed event is planted at puer.2001 with no host record");
            const int beforeParsed = eventCount();
            g_pluginLog.clear();
            Check(registerEventAt("puer", "puer", 2001, "puer.2001", "puer.2001_title",
                                  "puer.2001_desc", "puer.2001_ok") == 1,
                  "an event at an ordinal the engine already holds overrides it through the take-over");
            Check(eventCount() == beforeParsed + 1,
                  "the parsed override adds the host's record for the surviving object");
            const int parsedIndex = eventCount() - 1;
            Check(eventDescEntry(parsedIndex) != nullptr &&
                      *reinterpret_cast<const std::string*>(
                          static_cast<const unsigned char*>(eventDescEntry(parsedIndex)) + 0x10) ==
                          "puer.2001_desc",
                  "the surviving object carries the description the override built");
            Check(eventResolves(parsedIndex) == 1,
                  "and the engine's id lookup resolves puer.2001 to the record's object");
            Check(PluginLogged("event puer.2001 (mod 'puer') overrides the event the load already "
                               "had at id"),
                  "the parsed-event override line names the id and the object");
        }
    }

        {
            const int counterBefore = g_testEventCounter;
            const int blockBase = takeEventBlock("walkmod");
            Check(blockBase > 0, "the fixture took a block for the mod id");
            Check(registerEvent("walkmod", "walkmod_first", "walkmod_first_title",
                                "walkmod_first_desc", "walkmod_first_ok") == 1,
                  "a plain event is filed in the block");
            Check(eventId(eventCount() - 1) == blockBase, "at the block's base");
            Check(eventNamespace("walkmod", "walkmod") == blockBase,
                  "a namespace named after the mod's own id shares the block's base");
            const int before = eventCount();
            Check(registerEventAt("walkmod", "walkmod", 1, "walkmod.1",
                                  "walkmod_preserved_title", "walkmod_preserved_desc",
                                  "walkmod_preserved_ok") == 1,
                  "a preserved event is filed inside the block");
            Check(eventId(before) == blockBase + 1, "at base + its ordinal");
            Check(registerEvent("walkmod", "walkmod_after_preserved", "walkmod_after_title",
                                "walkmod_after_desc", "walkmod_after_ok") == 1,
                  "a plain registration after it still succeeds");
            Check(eventId(eventCount() - 1) == blockBase + 2,
                  "and takes the id after the preserved one, never its own");
            g_testEventCounter = counterBefore;
        }

    std::printf("\n[option tooltip: a custom line with no effect to wrap]\n");
    {
        // walkmod's block is already taken above, so a plain registration files there with no
        // second namespace block.
        const int before = eventCount();
        Check(registerEvent("walkmod", "line_only_event", "line_only_title", "line_only_desc",
                            "line_only_ok") == 1,
              "an event whose only option has no effect is registered");
        const int lineIndex = before;
        void* lineOption = eventOptionAt(lineIndex, 0);
        Check(lineOption != nullptr && eventOptionEffect(lineIndex, 0) == nullptr &&
                  VectorCountAt(lineOption, 0x110) == 0,
              "the option has no effect clause and its block at +0x100 holds no child");
        Check(setEffectTooltip("walkmod", "line_only_event", 0, 1, "poem_no_reg") == 1,
              "a custom_tooltip with no effect to wrap is built: the line is the whole option");
        Check(VectorCountAt(lineOption, 0x110) == 1,
              "the option's effect block now holds the wrapper");
        auto** lineChildren =
            *reinterpret_cast<void***>(static_cast<unsigned char*>(lineOption) + 0x110);
        void* lineWrapper = lineChildren != nullptr ? lineChildren[0] : nullptr;
        Check(lineWrapper != nullptr &&
                  *static_cast<void**>(lineWrapper) == static_cast<void*>(g_customTooltipVtable),
              "the wrapper is the engine's custom_tooltip class (its own vtable)");
        Check(lineWrapper != nullptr && VectorCountAt(lineWrapper, 0x10) == 0,
              "the wrapper holds no clause: the line is its only content");
        Check(lineWrapper != nullptr &&
                  std::strcmp(MsStringText(static_cast<unsigned char*>(lineWrapper) + 0x60),
                              "poem_no_reg") == 0,
              "the wrapper carries the localisation key at +0x60");
        Check(eventOptionEffect(lineIndex, 0) == lineWrapper,
              "the option slot names the wrapper the block holds");

        const int hiddenBefore = eventCount();
        Check(registerEvent("walkmod", "line_only_hidden_event", "line_only_hidden_title",
                            "line_only_hidden_desc", "line_only_hidden_ok") == 1,
              "a second effect-less option is registered");
        void* hiddenOption = eventOptionAt(hiddenBefore, 0);
        Check(setEffectTooltip("walkmod", "line_only_hidden_event", 0, 2, nullptr) == 1,
              "a hidden tooltip with no effect is built: the line is the whole option");
        Check(VectorCountAt(hiddenOption, 0x110) == 1,
              "the option's effect block now holds the hidden wrapper");
        auto** hiddenChildren =
            *reinterpret_cast<void***>(static_cast<unsigned char*>(hiddenOption) + 0x110);
        void* hiddenWrapper = hiddenChildren != nullptr ? hiddenChildren[0] : nullptr;
        Check(hiddenWrapper != nullptr &&
                  *static_cast<void**>(hiddenWrapper) == static_cast<void*>(g_hiddenTooltipVtable),
              "the wrapper is the engine's hidden_tooltip class (its own vtable)");
        Check(hiddenWrapper != nullptr &&
                  *reinterpret_cast<unsigned char*>(static_cast<unsigned char*>(hiddenWrapper) +
                                                    0x60) == 1,
              "the hidden class carries its flag at +0x60");
        Check(hiddenWrapper != nullptr && VectorCountAt(hiddenWrapper, 0x10) == 0,
              "the hidden wrapper holds no clause: there is no line to describe");
        Check(eventOptionEffect(hiddenBefore, 0) == hiddenWrapper,
              "the option slot names the hidden wrapper the block holds");
    }

    std::printf("\n[event namespace names: engine token spelling]\n");
    {
        const int savedTestCounter = g_testEventCounter;
        g_testEventCounter = 15000000;
        g_pluginLog.clear();
        const int mixedBase = eventNamespace("mixedmod", "LF_Core_Genetics");
        Check(mixedBase == 15000000,
              "a mixed-case namespace name (LF_Core_Genetics) is accepted");
        Check(eventNamespace("vanillamod", "LoR") == 15100000,
              "a mixed-case vanilla namespace name (LoR) is accepted");
        Check(eventNamespace("vanillamod", "ADV") == 15200000,
              "an upper-case namespace name (ADV) is accepted");
        const int eventBefore = eventCount();
        Check(registerEventAt("mixedmod", "LF_Core_Genetics", 7, "LF_Core_Genetics.7",
                              "lf_title", "lf_desc", "lf_ok") == 1,
              "an event under an upper-case namespace registers");
        Check(eventCount() == eventBefore + 1 && eventId(eventBefore) == mixedBase + 7,
              "the event is filed at the upper-case namespace base plus its ordinal");

        g_pluginLog.clear();
        Check(eventNamespace("mixedmod", "has.dot") < 0, "a namespace name with a dot is refused");
        Check(PluginLogged("contains a dot"), "the dot refusal names the dot");
        Check(eventNamespace("mixedmod", "1bad") < 0,
              "a namespace name with a leading digit is refused");
        Check(eventNamespace("mixedmod", "bad-dash") < 0,
              "a namespace name with a hyphen is refused");
        Check(eventNamespace("mixedmod", "name space") < 0,
              "a namespace name with a space is refused");
        g_testEventCounter = savedTestCounter;
    }

    std::printf("\n[host tables: more than 64 events, decisions, namespaces and blocks]\n");
    {
        constexpr int kBulk = 70;
        const int eventsBefore = eventCount();
        const int decisionsBefore = decisionCount();
        const int savedTestCounter = g_testEventCounter;
        g_testEventCounter = 20000000;
        const int counterBefore = eventCounterValue();

        int namespacesAccepted = 0;
        for (int index = 0; index < kBulk; ++index) {
            char name[64];
            std::snprintf(name, sizeof(name), "bulk_ns_%02d", index);
            if (eventNamespace("bulkmod", name) >= 0) ++namespacesAccepted;
        }
        Check(namespacesAccepted == kBulk,
              "70 namespaces register: the namespace table grows past 64");

        int blocksAccepted = 0;
        for (int index = 0; index < kBulk; ++index) {
            char mod[64];
            std::snprintf(mod, sizeof(mod), "bulkblock_%02d", index);
            if (takeEventBlock(mod) >= 0) ++blocksAccepted;
        }
        Check(blocksAccepted == kBulk,
              "70 event blocks register: the block table grows past 64");
        Check(eventCounterValue() == counterBefore + 2 * kBulk * 100000,
              "each namespace and event block advanced the counter one namespace block");

        g_pluginLog.clear();
        int eventsAccepted = 0;
        int decisionsAccepted = 0;
        for (int index = 0; index < kBulk; ++index) {
            char name[64];
            char title[64];
            char desc[64];
            char ok[64];
            std::snprintf(name, sizeof(name), "bulk_event_%02d", index);
            std::snprintf(title, sizeof(title), "bulk_event_%02d_title", index);
            std::snprintf(desc, sizeof(desc), "bulk_event_%02d_desc", index);
            std::snprintf(ok, sizeof(ok), "bulk_event_%02d_ok", index);
            if (registerEvent("bulkmod", name, title, desc, ok) == 1) ++eventsAccepted;
            std::snprintf(name, sizeof(name), "bulk_decision_%02d", index);
            if (registerDecision("bulkmod", name) == 1) ++decisionsAccepted;
        }
        Check(eventsAccepted == kBulk,
              "70 events register past the old 64 cap");
        Check(decisionsAccepted == kBulk,
              "70 decisions register past the old 64 cap");
        Check(eventCount() == eventsBefore + kBulk,
              "the event table holds all 70 new records");
        Check(decisionCount() == decisionsBefore + kBulk,
              "the decision table holds all 70 new records");
        Check(!PluginLogged("is full"), "no table-full refusal line is logged");
        Check(registerEvent("bulkmod", "bulk_event_00", "bulk_dup_title", "bulk_dup_desc",
                            "bulk_dup_ok") == 0,
              "the first-wins duplicate refusal still applies past 64 events");
        Check(registerDecision("bulkmod", "bulk_decision_00") == 0,
              "the duplicate refusal still applies past 64 decisions");
        Check(eventShutdown() == eventsBefore + kBulk,
              "every event record, including the bulk ones, tears down");
        Check(decisionShutdown() == decisionsBefore + kBulk,
              "every decision record, including the bulk ones, tears down");
        g_testEventCounter = savedTestCounter;
    }

}

}  // namespace ck2net_test
