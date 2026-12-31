// Game-thread dispatch: the native work queue, drained on the pump tick, and the save guard.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

using QueueFn = int (*)(void* item);
using SetExecutorFn = void (*)(void* executor);

struct RecordedWork {
    DWORD threadId;
    void* items[8];
    int count;
};

RecordedWork g_recorded{};

void __cdecl RecordExecutor(void* item) {
    g_recorded.threadId = GetCurrentThreadId();
    if (g_recorded.count < 8) g_recorded.items[g_recorded.count] = item;
    ++g_recorded.count;
}

void (*g_saveEventHook)(int) = nullptr;
int g_saveEventOnCall = -1;
int g_midDrainCalls = 0;

void __cdecl MidDrainSaveExecutor(void* item) {
    ++g_midDrainCalls;
    if (g_saveEventOnCall > 0) {
        --g_saveEventOnCall;
        if (g_saveEventOnCall == 0 && g_saveEventHook != nullptr) g_saveEventHook(1);
    }
    RecordExecutor(item);
}

struct TickRequest {
    int (*tick)();
    DWORD threadId;
};

DWORD WINAPI TickThreadProc(LPVOID parameter) {
    auto* request = static_cast<TickRequest*>(parameter);
    request->threadId = GetCurrentThreadId();
    request->tick();
    return 0;
}

struct OffThreadRandomCall {
    int (*randomValue)(int, int);
    int answer;
};

DWORD WINAPI OffThreadRandomProc(LPVOID parameter) {
    auto* call = static_cast<OffThreadRandomCall*>(parameter);
    call->answer = call->randomValue(5, 9);
    return 0;
}

}  // namespace

void RunGameThreadDispatchTests(HMODULE module) {
    std::printf("\n[game-thread dispatch: native queue, pump drain, save guard]\n");

    auto queueWork = reinterpret_cast<QueueFn>(GetProcAddress(module, "Ck2NetTest_QueueGameWork"));
    auto setExecutor =
        reinterpret_cast<SetExecutorFn>(GetProcAddress(module, "Ck2NetTest_SetGameWorkExecutor"));
    auto executorInstalled = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_GameWorkExecutorInstalled"));
    auto installedExecutor = reinterpret_cast<void* (*)()>(
        GetProcAddress(module, "Ck2NetTest_GameWorkExecutor"));
    auto drained = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_GameWorkDrained"));
    auto refused = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_GameWorkRefused"));
    auto deferred = reinterpret_cast<int (*)()>(
        GetProcAddress(module, "Ck2NetTest_GameWorkDeferredBySave"));
    auto depth = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_GameWorkQueueDepth"));
    auto saveEvent = reinterpret_cast<void (*)(int)>(GetProcAddress(module, "Ck2NetTest_SaveEvent"));
    auto saveSerialising =
        reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_SaveSerialising"));
    auto saveGuardClearedCount = reinterpret_cast<unsigned long long (*)()>(
        GetProcAddress(module, "Ck2NetTest_SaveGuardClearedCount"));
    auto setRegistryProbe =
        reinterpret_cast<void (*)(int)>(GetProcAddress(module, "Ck2NetTest_SetRegistryProbe"));
    auto resetRegistration = reinterpret_cast<void (*)()>(
        GetProcAddress(module, "Ck2NetTest_ResetRegistration"));
    auto tickOnce = reinterpret_cast<int (*)()>(GetProcAddress(module, "Ck2NetTest_Tick"));

    Check(queueWork != nullptr && setExecutor != nullptr && executorInstalled != nullptr &&
              installedExecutor != nullptr && drained != nullptr && refused != nullptr &&
              deferred != nullptr && depth != nullptr && saveEvent != nullptr &&
              saveSerialising != nullptr && saveGuardClearedCount != nullptr &&
              setRegistryProbe != nullptr && resetRegistration != nullptr && tickOnce != nullptr,
          "the game-thread dispatch seams are exported by the harness build");
    if (queueWork == nullptr || setExecutor == nullptr || executorInstalled == nullptr ||
        installedExecutor == nullptr || drained == nullptr || refused == nullptr ||
        deferred == nullptr || depth == nullptr || saveEvent == nullptr ||
        saveSerialising == nullptr || saveGuardClearedCount == nullptr ||
        setRegistryProbe == nullptr || resetRegistration == nullptr || tickOnce == nullptr)
        return;

    // Keep the registration handshake waiting so every tick below only drains the queue.
    setRegistryProbe(1000000);
    resetRegistration();
    void* const hostExecutor = installedExecutor();
    Check(hostExecutor != nullptr,
          "the managed host installed its executor thunk when it started on an earlier pump tick");
    setExecutor(nullptr);

    void* const firstToken = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x11));
    Check(queueWork(firstToken) == 1, "a plain token queues while no executor is installed");
    Check(depth() == 1, "the queue holds the token");
    const int drainedBefore = drained();
    tickOnce();
    Check(drained() == drainedBefore, "a tick with no executor installs nothing and drains nothing");
    Check(depth() == 1, "the token stays queued until an executor runs");

    std::memset(&g_recorded, 0, sizeof(g_recorded));
    setExecutor(reinterpret_cast<void*>(&RecordExecutor));
    Check(executorInstalled() == 1, "the executor thunk is installed in the table's slot");

    TickRequest request{tickOnce, 0};
    HANDLE thread = CreateThread(nullptr, 0, &TickThreadProc, &request, 0, nullptr);
    Check(thread != nullptr, "a second thread starts to act as the pump tick thread");
    if (thread != nullptr) {
        WaitForSingleObject(thread, 5000);
        CloseHandle(thread);
    }
    Check(g_recorded.count == 1 && g_recorded.items[0] == firstToken,
          "the pump tick handed the queued token to the executor");
    Check(g_recorded.threadId == request.threadId,
          "the executor ran on the thread that called the pump tick");
    Check(g_recorded.threadId != GetCurrentThreadId(),
          "the tick thread was a different thread from the test caller");
    Check(depth() == 0, "the drain leaves the queue empty");

    std::memset(&g_recorded, 0, sizeof(g_recorded));
    void* const tokens[3] = {
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x21)),
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x22)),
        reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x23)),
    };
    Check(queueWork(tokens[0]) == 1 && queueWork(tokens[1]) == 1 && queueWork(tokens[2]) == 1,
          "three tokens queue in order");
    tickOnce();
    Check(g_recorded.count == 3 && g_recorded.items[0] == tokens[0] &&
              g_recorded.items[1] == tokens[1] && g_recorded.items[2] == tokens[2],
          "the drain executes tokens in FIFO order");

    int accepted = 0;
    for (int index = 0; index < 256; ++index) {
        void* token = reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x100 + index));
        if (queueWork(token) == 1) ++accepted;
    }
    Check(accepted == 256, "the native queue accepts its full 256-token capacity");
    const int refusedBefore = refused();
    Check(queueWork(reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x999))) == 0 &&
              refused() == refusedBefore + 1,
          "a full queue refuses a token without blocking");
    const int drainedFull = drained();
    tickOnce();
    Check(drained() - drainedFull == 256 && depth() == 0,
          "one tick drains the full queue");

    auto guardLogLines = [&]() {
        int count = 0;
        for (const std::string& line : g_pluginLog)
            if (line.find("save guard: cleared at pump tick") != std::string::npos) ++count;
        return count;
    };
    const unsigned long long clearedBefore = saveGuardClearedCount();
    const int guardLinesBefore = guardLogLines();
    saveEvent(1);  // kSaveEvent_Serialiser: a serialiser with no completion event
    Check(saveSerialising() == 1, "a serialiser event sets the save guard");
    Check(queueWork(firstToken) == 1, "a token queues while a stale save guard is set");
    const int drainedBeforeSave = drained();
    tickOnce();
    Check(saveSerialising() == 0, "a pump tick clears a stale save guard");
    Check(saveGuardClearedCount() == clearedBefore + 1, "the stale guard clear is counted");
    Check(drained() == drainedBeforeSave + 1 && depth() == 0,
          "the token drains on the tick that clears the stale guard");
    Check(guardLogLines() == guardLinesBefore + 1,
          "a stale save guard logs one line at the pump tick");
    tickOnce();
    Check(guardLogLines() == guardLinesBefore + 1,
          "later ticks with no stale guard log no more lines");

    struct SavePair {
        int begin;
        int end;
        const char* label;
    };
    const SavePair savePairs[] = {
        {2, 3, "MagicSerialiser -> Written completes without a failsafe"},
        {4, 5, "LoadBegin -> LoadEnd completes without a failsafe"},
        {1, 6, "Serialiser -> AutoWritten completes without a failsafe"},
    };
    for (const SavePair& pair : savePairs) {
        const unsigned long long pairClearedBefore = saveGuardClearedCount();
        saveEvent(pair.begin);
        Check(saveSerialising() == 1, "a save/load event sets the guard");
        saveEvent(pair.end);
        Check(saveSerialising() == 0, "the completion event clears the guard");
        Check(queueWork(firstToken) == 1, "a token queues after a completed save/load");
        const int beforeEvent = drained();
        tickOnce();
        Check(drained() == beforeEvent + 1 && depth() == 0 &&
                  saveGuardClearedCount() == pairClearedBefore,
              pair.label);
    }

    // The guard is checked once per tick before the drain loop: a flag set by a drained job
    // does not stop the remaining tokens already being drained in that tick.
    g_saveEventHook = saveEvent;
    g_saveEventOnCall = 1;
    g_midDrainCalls = 0;
    setExecutor(reinterpret_cast<void*>(&MidDrainSaveExecutor));
    const int drainedMidBefore = drained();
    const unsigned long long midClearedBefore = saveGuardClearedCount();
    const int midGuardLinesBefore = guardLogLines();
    Check(queueWork(tokens[0]) == 1 && queueWork(tokens[1]) == 1,
          "two tokens queue before the mid-drain save test");
    tickOnce();
    Check(g_midDrainCalls == 2 && drained() == drainedMidBefore + 2 && depth() == 0,
          "a save guard set mid-drain does not stop the rest of that tick's tokens");
    Check(saveSerialising() == 1 && saveGuardClearedCount() == midClearedBefore,
          "the mid-drain guard stays set after the tick");
    Check(queueWork(firstToken) == 1, "a token queues while the mid-drain guard is stale");
    const int drainedAfterMid = drained();
    tickOnce();
    Check(drained() == drainedAfterMid + 1 && depth() == 0 && saveSerialising() == 0 &&
              saveGuardClearedCount() == midClearedBefore + 1,
          "the next tick clears the mid-drain guard and drains");
    Check(guardLogLines() == midGuardLinesBefore,
          "a repeated stale guard clear does not log another line");

    setExecutor(nullptr);
    Check(executorInstalled() == 0, "the executor slot clears back to empty");
    setExecutor(hostExecutor);
    Check(executorInstalled() == 1,
          "the managed host's executor is restored for the later checks");

    std::printf("\n[me.Random: game-thread only]\n");
    auto seedRandom = reinterpret_cast<void (*)(unsigned long long)>(
        GetProcAddress(module, "Ck2NetTest_SeedRandom"));
    auto randomValue = reinterpret_cast<int (*)(int, int)>(
        GetProcAddress(module, "Ck2NetTest_RandomValue"));
    auto randomState = reinterpret_cast<unsigned long long (*)()>(
        GetProcAddress(module, "Ck2NetTest_RandomState"));
    Check(seedRandom != nullptr && randomValue != nullptr && randomState != nullptr,
          "the Random seams are exported");
    if (seedRandom != nullptr && randomValue != nullptr && randomState != nullptr) {
        constexpr unsigned long long kSeed = 0x0123456789ABCDEFull;
        seedRandom(kSeed);
        const unsigned long long stateBefore = randomState();
        g_pluginLog.clear();

        OffThreadRandomCall call{randomValue, 123};
        HANDLE thread = CreateThread(nullptr, 0, &OffThreadRandomProc, &call, 0, nullptr);
        Check(thread != nullptr, "a mod thread starts for an off-thread me.Random call");
        if (thread != nullptr) {
            WaitForSingleObject(thread, 5000);
            CloseHandle(thread);
        }
        Check(call.answer == 5, "off-thread Random(5, 9) is refused with min (5)");
        Check(randomState() == stateBefore,
              "off-thread Random leaves the splitmix64 state unchanged");
        int refusedLines = 0;
        for (const std::string& line : g_pluginLog) {
            if (line.find("me.Random called off the game thread - refused") != std::string::npos)
                ++refusedLines;
        }
        Check(refusedLines == 1, "off-thread Random logs one refusal line");

        OffThreadRandomCall second{randomValue, 77};
        HANDLE secondThread =
            CreateThread(nullptr, 0, &OffThreadRandomProc, &second, 0, nullptr);
        Check(secondThread != nullptr, "a second mod thread starts for the same call");
        if (secondThread != nullptr) {
            WaitForSingleObject(secondThread, 5000);
            CloseHandle(secondThread);
        }
        Check(second.answer == 5 && randomState() == stateBefore,
              "a repeated off-thread call is refused and still leaves the state unchanged");
        int refusedAfterSecond = 0;
        for (const std::string& line : g_pluginLog) {
            if (line.find("me.Random called off the game thread - refused") != std::string::npos)
                ++refusedAfterSecond;
        }
        Check(refusedAfterSecond == 1, "the refusal line is written once, not per call");

        seedRandom(kSeed);
        const int expectedFirst = randomValue(0, 1000);
        seedRandom(kSeed);
        Check(randomValue(0, 1000) == expectedFirst,
              "the game thread still replays the splitmix64 stream after a refused call");
    }
}

}  // namespace ck2net_test
