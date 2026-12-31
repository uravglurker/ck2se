// Timed character flags: the daily sweep, the index rebuild and the daily update detour.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

constexpr int kTimedFlagCapacity = 16;
alignas(16) unsigned char g_timedRecords[2][0xD70];
std::int32_t g_timedIds[2][kTimedFlagCapacity];
std::int32_t g_timedDates[2][kTimedFlagCapacity];

unsigned char* TimedCharacter(int slot) {
    return g_worldCharacters[slot];
}

void* TimedStore(int slot) {
    return g_timedRecords[slot] + ck2net::kRecordFlagStoreOffset;
}

void InstallTimedStore(int slot, void* character, int count) {
    unsigned char* record = g_timedRecords[slot];
    std::memset(record, 0, 0xD70);
    std::memset(g_timedIds[slot], 0, sizeof(g_timedIds[slot]));
    std::memset(g_timedDates[slot], 0, sizeof(g_timedDates[slot]));
    Place(character, ck2net::kCharacterRecordOffset, static_cast<void*>(record));
    const std::size_t store = ck2net::kRecordFlagStoreOffset;
    Place(record, store + ck2net::kFlagStoreIdBeginOffset, static_cast<void*>(g_timedIds[slot]));
    Place(record, store + ck2net::kFlagStoreIdEndOffset,
          static_cast<void*>(g_timedIds[slot] + count));
    Place(record, store + 0x20,
          static_cast<void*>(g_timedIds[slot] + kTimedFlagCapacity));
    Place(record, store + ck2net::kFlagStoreDateBeginOffset,
          static_cast<void*>(g_timedDates[slot]));
    Place(record, store + ck2net::kFlagStoreDateEndOffset,
          static_cast<void*>(g_timedDates[slot] + count));
    Place(record, store + 0x38,
          static_cast<void*>(g_timedDates[slot] + kTimedFlagCapacity));
}

int TimedStoreCount(int slot) {
    void* store = TimedStore(slot);
    auto* begin = Placed<std::int32_t*>(store, ck2net::kFlagStoreIdBeginOffset);
    auto* end = Placed<std::int32_t*>(store, ck2net::kFlagStoreIdEndOffset);
    return begin != nullptr && end != nullptr ? static_cast<int>(end - begin) : -1;
}

int TimedStoreFind(int slot, int flagId) {
    void* store = TimedStore(slot);
    auto* begin = Placed<std::int32_t*>(store, ck2net::kFlagStoreIdBeginOffset);
    auto* end = Placed<std::int32_t*>(store, ck2net::kFlagStoreIdEndOffset);
    for (std::int32_t* flag = begin; flag != nullptr && flag != end; ++flag) {
        if (*flag == flagId) return static_cast<int>(flag - begin);
    }
    return -1;
}

void TimedStoreErase(int slot, int flagId) {
    const int index = TimedStoreFind(slot, flagId);
    if (index < 0) return;
    const int count = TimedStoreCount(slot);
    g_timedIds[slot][index] = g_timedIds[slot][count - 1];
    g_timedDates[slot][index] = g_timedDates[slot][count - 1];
    void* store = TimedStore(slot);
    Place(store, ck2net::kFlagStoreIdEndOffset,
          static_cast<void*>(g_timedIds[slot] + count - 1));
    Place(store, ck2net::kFlagStoreDateEndOffset,
          static_cast<void*>(g_timedDates[slot] + count - 1));
}

void TimedStoreAppend(int slot, int flagId, int date) {
    const int count = TimedStoreCount(slot);
    g_timedIds[slot][count] = flagId;
    g_timedDates[slot][count] = date;
    void* store = TimedStore(slot);
    Place(store, ck2net::kFlagStoreIdEndOffset,
          static_cast<void*>(g_timedIds[slot] + count + 1));
    Place(store, ck2net::kFlagStoreDateEndOffset,
          static_cast<void*>(g_timedDates[slot] + count + 1));
}

int InternTestFlag(const char* name) {
    std::string key(name);
    return StandInFlagIntern(&key);
}

}  // namespace

void __cdecl StandInTrampolineDailyUpdate(void* world) {
    ++g_dailyUpdateTrampolineCalls;
    g_dailyUpdateTrampolineWorld = world;
    if (g_sweepMonitorStore != nullptr) {
        const auto* bytes = static_cast<const unsigned char*>(g_sweepMonitorStore);
        const auto* begin = *reinterpret_cast<std::int32_t* const*>(
            bytes + ck2net::kFlagStoreIdBeginOffset);
        const auto* end = *reinterpret_cast<std::int32_t* const*>(
            bytes + ck2net::kFlagStoreIdEndOffset);
        g_dailyTrampolineFlagCount =
            begin != nullptr && end != nullptr ? static_cast<int>(end - begin) : -1;
    }
}

void RunTimedFlagTests(HMODULE module) {
    std::printf("\n[timed flags: the daily sweep, the index rebuild and the daily update hook]\n");

    auto resetFlags = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetTimedFlags"));
    auto installHook = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_InstallDailyUpdateHook"));
    auto runDetour = reinterpret_cast<void (*)(void*)>(
        GetProcAddress(module, "Ck2NetTest_RunDailyUpdateDetour"));
    auto hookInstalled = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_TimedFlagsHookInstalled"));
    auto setHookInstalled = reinterpret_cast<void (*)(int)>(
        GetProcAddress(module, "Ck2NetTest_SetTimedFlagsHookInstalled"));
    auto indexCount = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_TimedFlagIndexCount"));
    auto indexEntry = reinterpret_cast<int (*)(int, int*, int*, int*)>(
        GetProcAddress(module, "Ck2NetTest_TimedFlagIndexEntry"));
    auto runSweep = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_RunTimedFlagSweep"));
    auto flagDaysLeft = reinterpret_cast<int (*)(void*, const char*, int*)>(
        GetProcAddress(module, "Ck2NetTest_FlagDaysLeft"));
    auto setTimedFlag = reinterpret_cast<void (*)(void*, const char*, int)>(
        GetProcAddress(module, "Ck2NetTest_SetTimedFlag"));
    auto reduceFlagDays = reinterpret_cast<int (*)(void*, const char*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ReduceFlagDays"));
    auto extendFlagDays = reinterpret_cast<int (*)(void*, const char*, int, int*)>(
        GetProcAddress(module, "Ck2NetTest_ExtendFlagDays"));
    Check(resetFlags != nullptr && installHook != nullptr && runDetour != nullptr &&
              hookInstalled != nullptr && setHookInstalled != nullptr &&
              indexCount != nullptr && indexEntry != nullptr && runSweep != nullptr &&
              flagDaysLeft != nullptr && setTimedFlag != nullptr &&
              reduceFlagDays != nullptr && extendFlagDays != nullptr,
          "the timed flag seams are exported");
    if (resetFlags == nullptr || installHook == nullptr || runDetour == nullptr ||
        hookInstalled == nullptr || setHookInstalled == nullptr || indexCount == nullptr ||
        indexEntry == nullptr || runSweep == nullptr || flagDaysLeft == nullptr ||
        setTimedFlag == nullptr || reduceFlagDays == nullptr || extendFlagDays == nullptr)
        return;

    // Sweep: the deadline survives until the new day reaches it, then clears at date <= now.
    {
        resetFlags();
        setHookInstalled(1);
        FillWorldFixtures();
        ResetStandInFlags();
        g_currentDateWord = 1000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        setTimedFlag(TimedCharacter(0), "timed", 3);
        Check(indexCount() == 1 && TimedStoreCount(0) == 1 && g_timedDates[0][0] == 1072,
              "SetTimedFlag writes the deadline and one index entry");
        g_currentDateWord = 1048;
        Check(runSweep() == 1 && TimedStoreCount(0) == 1,
              "the sweep keeps a deadline that is still after now");
        g_currentDateWord = 1072;
        const int clearCallsBefore = g_flagClearCalls;
        Check(runSweep() == 0 && TimedStoreCount(0) == 0 &&
                  g_flagClearCalls == clearCallsBefore + 1,
              "the sweep clears a timed flag at date <= now through the flag clear body");

        // Advance by one day without clearing: also accepted as expired.
        resetFlags();
        setHookInstalled(1);
        ResetStandInFlags();
        g_currentDateWord = 2000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        setTimedFlag(TimedCharacter(0), "overdue", 1);
        Check(runSweep() == 1, "the sweep builds the index while the deadline is still ahead");
        g_currentDateWord = 2048;
        Check(runSweep() == 0 && TimedStoreCount(0) == 0,
              "the sweep clears a deadline that passed on an earlier tick");
    }

    // Re-stamped by a script or plain set: the entry is dropped and the flag stays held.
    {
        resetFlags();
        setHookInstalled(1);
        ResetStandInFlags();
        FillWorldFixtures();
        g_currentDateWord = 3000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        setTimedFlag(TimedCharacter(0), "restamped", 5);
        const int flagId = InternTestFlag("restamped");
        Check(indexCount() == 1 && flagId == g_timedIds[0][0],
              "the timed flag is indexed before the re-stamp");
        Check(runSweep() == 1, "the first sweep marks the index built before the re-stamp");
        g_currentDateWord = 3050;
        StandInFlagSet(TimedStore(0), flagId);
        const int clearCallsBefore = g_flagClearCalls;
        Check(runSweep() == 0 && TimedStoreCount(0) == 1 &&
                  g_flagClearCalls == clearCallsBefore,
              "the sweep drops a re-stamped entry and leaves the flag held");
        int days = -99;
        Check(flagDaysLeft(TimedCharacter(0), "restamped", &days) == 1 && days == -1,
              "the re-stamped flag reads as a plain held flag");

        // Absent entry: a flag cleared directly drops its index entry with no extra clear.
        resetFlags();
        setHookInstalled(1);
        ResetStandInFlags();
        g_currentDateWord = 3000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        setTimedFlag(TimedCharacter(0), "cleared", 3);
        const int clearedId = InternTestFlag("cleared");
        TimedStoreErase(0, clearedId);
        Check(runSweep() == 0 && indexCount() == 0,
              "the sweep drops an index entry whose flag is absent from the store");

        // Dead character: its index entry is dropped.
        resetFlags();
        setHookInstalled(1);
        ResetStandInFlags();
        g_currentDateWord = 3000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        setTimedFlag(TimedCharacter(0), "dead_char", 3);
        Place(TimedCharacter(0), ck2net::kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(0));
        Check(runSweep() == 0 && indexCount() == 0 && TimedStoreCount(0) == 1,
              "the sweep drops a dead character's entry without clearing the flag");
        Place(TimedCharacter(0), ck2net::kCharacterValidityFlagsOffset,
              static_cast<unsigned char>(ck2net::kCharacterValidBit));
    }

    // Epoch rebuild: keeps dates[i] >= now and clears a deadline equal to the new day in the
    // same pass; a flag at or before the saved date stays a plain held flag.
    {
        resetFlags();
        setHookInstalled(1);
        ResetStandInFlags();
        FillWorldFixtures();
        g_currentDateWord = 3024;
        InstallTimedStore(0, TimedCharacter(0), 0);
        InstallTimedStore(1, TimedCharacter(1), 0);
        const int future = InternTestFlag("saved_future");
        const int equal = InternTestFlag("saved_equal");
        const int past = InternTestFlag("saved_past");
        TimedStoreAppend(0, future, 3072);
        TimedStoreAppend(0, equal, 3024);
        TimedStoreAppend(0, past, 3000);
        TimedStoreAppend(1, future, 3096);
        const int clearCallsBefore = g_flagClearCalls;
        Check(runSweep() == 2 && indexCount() == 2,
              "the first sweep rebuilds the index from dates at or after now");
        int characterId = 0;
        int flagId = -1;
        int deadline = 0;
        Check(indexEntry(0, &characterId, &flagId, &deadline) &&
                  indexEntry(1, &characterId, &flagId, &deadline),
              "both rebuilt entries are readable");
        bool sawFuture = false;
        bool sawSecond = false;
        for (int index = 0; index < indexCount(); ++index) {
            if (!indexEntry(index, &characterId, &flagId, &deadline)) continue;
            if (characterId == 11 && flagId == future && deadline == 3072) sawFuture = true;
            if (characterId == 12 && flagId == future && deadline == 3096) sawSecond = true;
        }
        Check(sawFuture && sawSecond,
              "the rebuild keeps the deadlines strictly after the new day");
        Check(TimedStoreFind(0, equal) < 0 && TimedStoreFind(0, past) >= 0 &&
                  g_flagClearCalls == clearCallsBefore + 1,
              "the rebuild clears the deadline equal to the new day and keeps the past flag");
        int days = -99;
        Check(flagDaysLeft(TimedCharacter(0), "saved_past", &days) == 1 && days == -1 &&
                  flagDaysLeft(TimedCharacter(0), "saved_future", &days) == 1 && days == 2,
              "the rebuilt flags answer their remaining days or no deadline");

        // A load epoch bump drops the old index and rebuilds from the store.
        g_currentDateWord = 3024;
        TimedStoreErase(1, future);
        const int loaded = InternTestFlag("after_load");
        TimedStoreAppend(1, loaded, 4000);
        if (g_worldCtorDetour != nullptr) {
            reinterpret_cast<void(__cdecl*)()>(g_worldCtorDetour)();
        }
        Check(runSweep() == 2 && TimedStoreFind(1, loaded) >= 0,
              "an epoch change rebuilds the index and discovers a flag parsed by the load");
        bool sawLoaded = false;
        for (int index = 0; index < indexCount(); ++index) {
            if (indexEntry(index, &characterId, &flagId, &deadline) && characterId == 12 &&
                flagId == loaded && deadline == 4000)
                sawLoaded = true;
        }
        Check(sawLoaded, "the rebuilt index holds the loaded flag's deadline");
    }

    // A faulting date read abandons the sweep with one line.
    {
        resetFlags();
        setHookInstalled(1);
        ResetStandInFlags();
        FillWorldFixtures();
        g_currentDateWord = 5000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        g_currentDateFault = true;
        g_pluginLog.clear();
        runSweep();
        int faultLines = 0;
        for (const std::string& line : g_pluginLog)
            if (line.find("timed flag sweep") != std::string::npos) ++faultLines;
        runSweep();
        int faultLinesAfter = 0;
        for (const std::string& line : g_pluginLog)
            if (line.find("timed flag sweep") != std::string::npos) ++faultLinesAfter;
        Check(faultLines == 1 && faultLinesAfter == 1,
              "a sweep fault abandons with one log line, once per process");
        g_currentDateFault = false;
    }

    // Hook refusal fails closed for Set and Extend; reads and reduce still work.
    {
        resetFlags();
        ResetStandInFlags();
        FillWorldFixtures();
        g_currentDateWord = 5000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        g_flagNextId = 0;
        const int heldId = InternTestFlag("held_future");
        TimedStoreAppend(0, heldId, 5072);
        g_refuseDailyUpdate = true;
        g_dailyUpdateInstalledId = -1;
        g_pluginLog.clear();
        Check(installHook() == 0 && hookInstalled() == 0,
              "a refused InstallByID leaves the daily hook uninstalled");
        int installLines = 0;
        for (const std::string& line : g_pluginLog)
            if (line.find("daily update") != std::string::npos) ++installLines;
        Check(installLines == 1, "the refused daily update detour logs one line");

        g_pluginLog.clear();
        int days = -99;
        int left = -99;
        Check(flagDaysLeft(TimedCharacter(0), "held_future", &days) == 1 && days == 3,
              "FlagDaysLeft still works without the daily hook");
        Check(extendFlagDays(TimedCharacter(0), "held_future", 1, &left) == 0 &&
                  g_timedDates[0][0] == 5072,
              "ExtendFlag refuses without the daily hook and leaves the date unchanged");
        Check(reduceFlagDays(TimedCharacter(0), "held_future", 1, &left) == 1 && left == 2 &&
                  g_timedDates[0][0] == 5048,
              "ReduceFlag still works without the daily hook");
        setTimedFlag(TimedCharacter(0), "new_timed", 2);
        Check(TimedStoreCount(0) == 1 &&
                  TimedStoreFind(0, InternTestFlag("new_timed")) < 0,
              "SetTimedFlag refuses without the daily hook and writes nothing");
        int hookLines = 0;
        for (const std::string& line : g_pluginLog)
            if (line.find("daily update hook") != std::string::npos) ++hookLines;
        Check(hookLines == 1,
              "the hook-missing refusal is one line, once per process");
        g_refuseDailyUpdate = false;

        g_pluginLog.clear();
        Check(installHook() == 1 && hookInstalled() == 1 &&
                  g_dailyUpdateInstalledId == 13736 && g_dailyUpdateDetour != nullptr,
              "the daily update detour installs at id 13736 when InstallByID accepts it");
        Check(PluginLogged("detour installed: daily update"),
              "the installed daily update detour is logged");

        // Missing id: one line and still inert.
        resetFlags();
        g_missingDailyUpdate = true;
        g_pluginLog.clear();
        Check(installHook() == 0 && hookInstalled() == 0,
              "an unresolvable daily update id leaves the hook uninstalled");
        int missingLines = 0;
        for (const std::string& line : g_pluginLog)
            if (line.find("timed character flags") != std::string::npos) ++missingLines;
        Check(missingLines == 1, "the missing daily update id is one refusal line");
        g_missingDailyUpdate = false;
    }

    // The installed detour runs the sweep before the trampoline.
    {
        resetFlags();
        ResetStandInFlags();
        FillWorldFixtures();
        g_refuseDailyUpdate = false;
        g_pluginLog.clear();
        Check(installHook() == 1 && hookInstalled() == 1,
              "the daily update detour installs again for the run");
        g_currentDateWord = 6000;
        InstallTimedStore(0, TimedCharacter(0), 0);
        setTimedFlag(TimedCharacter(0), "detour_flag", 2);
        g_currentDateWord = 6048;
        g_sweepMonitorStore = TimedStore(0);
        g_dailyUpdateTrampolineCalls = 0;
        g_dailyUpdateTrampolineWorld = nullptr;
        g_dailyTrampolineFlagCount = -1;
        runDetour(g_world);
        Check(g_dailyUpdateTrampolineCalls == 1 && g_dailyUpdateTrampolineWorld == g_world,
              "the installed detour calls the trampoline with the world after the sweep");
        Check(TimedStoreCount(0) == 0 && indexCount() == 0,
              "the sweep inside the detour clears the expired flag");
        Check(g_dailyTrampolineFlagCount == 0,
              "the flag was already cleared when the trampoline ran (sweep first)");
        g_sweepMonitorStore = nullptr;
    }

    resetFlags();
    setHookInstalled(0);
    g_currentDateFault = false;
    g_refuseDailyUpdate = false;
    g_missingDailyUpdate = false;
}

}  // namespace ck2net_test
