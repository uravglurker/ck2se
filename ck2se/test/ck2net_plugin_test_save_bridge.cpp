// The co-save save-event bridge: observer install, forwarding, path resolution and SessionReset.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

namespace {

struct TestCoSaveEvent {
    int event;
    int flags;
    int result;
    int ironman;
    const char* streamPath;
    const char* saveName;
    const char* absolutePath;
};
static_assert(sizeof(TestCoSaveEvent) == 40, "the CoSaveEvent mirror is 40 bytes on x64");

struct RecordedCoSaveEvent {
    int calls = 0;
    int event = -1;
    int flags = 0;
    int result = 0;
    int ironman = 0;
    bool hasStreamPath = false;
    bool hasSaveName = false;
    bool hasAbsolutePath = false;
    std::string streamPath;
    std::string saveName;
    std::string absolutePath;
};

RecordedCoSaveEvent g_recorded{};

void __cdecl RecordCoSaveEvent(const TestCoSaveEvent* event) {
    if (event == nullptr) return;
    ++g_recorded.calls;
    g_recorded.event = event->event;
    g_recorded.flags = event->flags;
    g_recorded.result = event->result;
    g_recorded.ironman = event->ironman;
    g_recorded.hasStreamPath = event->streamPath != nullptr;
    g_recorded.hasSaveName = event->saveName != nullptr;
    g_recorded.hasAbsolutePath = event->absolutePath != nullptr;
    g_recorded.streamPath = event->streamPath != nullptr ? event->streamPath : "";
    g_recorded.saveName = event->saveName != nullptr ? event->saveName : "";
    g_recorded.absolutePath = event->absolutePath != nullptr ? event->absolutePath : "";
}

int CountPluginLines(const char* needle) {
    int count = 0;
    for (const std::string& line : g_pluginLog)
        if (line.find(needle) != std::string::npos) ++count;
    return count;
}

}  // namespace

void RunSaveBridgeTests(HMODULE module) {
    std::printf("\n[co-save save-event bridge: forwarding, path join, SessionReset]\n");

    using SetActiveUserDirectoryFn = void (*)(const char*);
    using SaveEventFullFn = void (*)(int, const char*, int, int, int);
    using SetSaveObserverFn = void (*)(void*);
    using SaveObserverInstalledFn = int (*)();
    using SaveObserverFn = void* (*)();
    using SaveSerialisingFn = int (*)();
    using SetSaveSerialisingFn = void (*)(int);
    using SaveGuardClearedCountFn = unsigned long long (*)();
    using TickFn = int (*)();
    using ActiveUserDirectorySourceFn = void* (*)();
    using RestoreActiveUserDirectorySourceFn = void (*)(void*);

    auto setActiveUserDirectory = reinterpret_cast<SetActiveUserDirectoryFn>(
        GetProcAddress(module, "Ck2NetTest_SetActiveUserDirectory"));
    auto saveEventFull =
        reinterpret_cast<SaveEventFullFn>(GetProcAddress(module, "Ck2NetTest_SaveEventFull"));
    auto setSaveObserver =
        reinterpret_cast<SetSaveObserverFn>(GetProcAddress(module, "Ck2NetTest_SetSaveObserver"));
    auto observerInstalled = reinterpret_cast<SaveObserverInstalledFn>(
        GetProcAddress(module, "Ck2NetTest_SaveObserverInstalled"));
    auto saveObserver =
        reinterpret_cast<SaveObserverFn>(GetProcAddress(module, "Ck2NetTest_SaveObserver"));
    auto saveSerialising =
        reinterpret_cast<SaveSerialisingFn>(GetProcAddress(module, "Ck2NetTest_SaveSerialising"));
    auto setSaveSerialising = reinterpret_cast<SetSaveSerialisingFn>(
        GetProcAddress(module, "Ck2NetTest_SetSaveSerialising"));
    auto saveGuardClearedCount = reinterpret_cast<SaveGuardClearedCountFn>(
        GetProcAddress(module, "Ck2NetTest_SaveGuardClearedCount"));
    auto tick = reinterpret_cast<TickFn>(GetProcAddress(module, "Ck2NetTest_Tick"));
    auto activeUserDirectorySource = reinterpret_cast<ActiveUserDirectorySourceFn>(
        GetProcAddress(module, "Ck2NetTest_ActiveUserDirectorySource"));
    auto restoreActiveUserDirectorySource = reinterpret_cast<RestoreActiveUserDirectorySourceFn>(
        GetProcAddress(module, "Ck2NetTest_RestoreActiveUserDirectorySource"));
    Check(setActiveUserDirectory != nullptr && saveEventFull != nullptr &&
              setSaveObserver != nullptr && observerInstalled != nullptr &&
              saveObserver != nullptr && saveSerialising != nullptr &&
              setSaveSerialising != nullptr && saveGuardClearedCount != nullptr &&
              tick != nullptr && activeUserDirectorySource != nullptr &&
              restoreActiveUserDirectorySource != nullptr,
          "the save-event bridge seams are exported");
    if (setActiveUserDirectory == nullptr || saveEventFull == nullptr ||
        setSaveObserver == nullptr || observerInstalled == nullptr || saveObserver == nullptr ||
        saveSerialising == nullptr || setSaveSerialising == nullptr ||
        saveGuardClearedCount == nullptr || tick == nullptr ||
        activeUserDirectorySource == nullptr || restoreActiveUserDirectorySource == nullptr)
        return;

    void* const savedActiveSource = activeUserDirectorySource();
    void* const savedObserver = saveObserver();
    Check(observerInstalled() == 1,
          "the managed host installed its save-event observer through ABI 107");
    setSaveObserver(nullptr);
    Check(observerInstalled() == 0, "a null observer clears the observer slot");
    setSaveObserver(reinterpret_cast<void*>(&RecordCoSaveEvent));
    Check(observerInstalled() == 1, "the recording observer installs in the slot");

    const char* activeUserDir = "C:\\fixture-user\\Playset";
    setActiveUserDirectory(activeUserDir);
    const std::string expectedAbsolute = std::string(activeUserDir) + "\\save games\\Probe.ck2";

    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(3, "save games/Probe.ck2", 2, 0, 0);  // Written
    Check(g_recorded.calls == 1 && g_recorded.event == 1 && g_recorded.flags == 2 &&
              g_recorded.result == 0 && g_recorded.ironman == 0,
          "Written forwards as event 1 with flags and result");
    Check(g_recorded.hasStreamPath && g_recorded.streamPath == "save games/Probe.ck2" &&
              g_recorded.hasSaveName && g_recorded.saveName == "Probe.ck2" &&
              g_recorded.hasAbsolutePath && g_recorded.absolutePath == expectedAbsolute,
          "Written carries the relative path, the save name and the active-directory join");
    Check(saveSerialising() == 0, "Written leaves the save guard clear");

    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(6, "save games/autosave.ck2", 4, 0, 0);  // AutoWritten
    Check(g_recorded.calls == 1 && g_recorded.event == 2 && g_recorded.flags == 4 &&
              g_recorded.absolutePath ==
                  std::string(activeUserDir) + "\\save games\\autosave.ck2",
          "AutoWritten forwards as event 2 with the autosave path");

    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(3, "save games/Probe.ck2", 0, 0, 1);  // Written on an ironman session
    Check(g_recorded.calls == 1 && g_recorded.event == 1 && g_recorded.ironman == 1,
          "the ironman byte is carried through the observer event");

    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(4, "save games/Probe.ck2", 0, 0, 0);  // LoadBegin
    Check(g_recorded.calls == 1 && g_recorded.event == 3 && g_recorded.flags == 0 &&
              g_recorded.absolutePath == expectedAbsolute,
          "LoadBegin forwards as event 3 with the load path");
    Check(saveSerialising() == 1, "LoadBegin sets the save guard");
    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(5, "save games/Probe.ck2", 0, 6, 0);  // LoadEnd
    Check(g_recorded.calls == 1 && g_recorded.event == 4 && g_recorded.result == 6 &&
              g_recorded.absolutePath == expectedAbsolute,
          "LoadEnd forwards as event 4 with the remembered path and the core result field");
    Check(saveSerialising() == 0, "LoadEnd clears the save guard");

    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(5, nullptr, 16, 0, 0);  // LoadEnd without a path (cloud/multiplayer)
    Check(g_recorded.calls == 1 && g_recorded.event == 4 && g_recorded.flags == 16 &&
              !g_recorded.hasStreamPath && !g_recorded.hasSaveName &&
              !g_recorded.hasAbsolutePath,
          "LoadEnd without a path forwards with null path fields");

    int refusedBefore = CountPluginLines("refused a path outside save games/");
    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(3, "save games/../evil.ck2", 0, 0, 0);
    Check(g_recorded.calls == 1 && g_recorded.event == 1 && g_recorded.hasStreamPath &&
              g_recorded.streamPath == "save games/../evil.ck2" && !g_recorded.hasAbsolutePath &&
              CountPluginLines("refused a path outside save games/") == refusedBefore + 1,
          "a relative path with .. forwards with a null absolute path and one log line");
    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(3, "C:\\evil.ck2", 0, 0, 0);
    Check(g_recorded.calls == 1 && g_recorded.hasStreamPath && !g_recorded.hasAbsolutePath &&
              CountPluginLines("refused a path outside save games/") == refusedBefore + 2,
          "a rooted path forwards with a null absolute path and one log line");

    setActiveUserDirectory(nullptr);
    const int unresolvedBefore = CountPluginLines("active user directory did not resolve");
    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(3, "save games/Probe.ck2", 0, 0, 0);
    saveEventFull(4, "save games/Probe.ck2", 0, 0, 0);
    Check(g_recorded.calls == 2 && g_recorded.event == 3 && !g_recorded.hasAbsolutePath &&
              CountPluginLines("active user directory did not resolve") == unresolvedBefore + 1,
          "an unresolved active user directory logs one line per process and forwards null");
    setSaveSerialising(0);

    std::string longUserDir = "C:\\";
    longUserDir.append(897, 'd');
    setActiveUserDirectory(longUserDir.c_str());
    std::string longRelative = "save games/";
    longRelative.append(200, 'a');
    longRelative += ".ck2";
    const int truncationBefore = CountPluginLines("is too long");
    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(3, longRelative.c_str(), 0, 0, 0);
    Check(g_recorded.calls == 1 && g_recorded.hasStreamPath && !g_recorded.hasAbsolutePath &&
              CountPluginLines("is too long") == truncationBefore + 1,
          "an absolute path past the 1024-byte buffer forwards null with one log line");
    setActiveUserDirectory(activeUserDir);

    g_recorded = RecordedCoSaveEvent{};
    saveEventFull(1, "save games/Probe.ck2", 0, 0, 0);  // Serialiser: guard only
    Check(g_recorded.calls == 0 && saveSerialising() == 1,
          "the serialiser event sets the guard and is not forwarded");
    saveEventFull(2, "save games/Probe.ck2", 0, 0, 0);  // MagicSerialiser: guard only
    Check(g_recorded.calls == 0 && saveSerialising() == 1,
          "the magic serialiser event sets the guard and is not forwarded");
    saveEventFull(3, "save games/Probe.ck2", 0, 0, 0);
    Check(g_recorded.calls == 1 && saveSerialising() == 0,
          "Written after a serialiser event forwards and clears the guard");

    // SessionReset: leaving inGame forwards event 0 once per transition, not while the guard is held.
    void* const savedWorld = g_worldCell;
    void* const savedIdler = g_idlerCell;
    int worldToken = 0;
    int idlerToken = 0;
    g_worldCell = &worldToken;
    g_idlerCell = &idlerToken;
    g_recorded = RecordedCoSaveEvent{};
    tick();
    Check(g_recorded.calls == 0, "entering inGame does not forward SessionReset");
    g_idlerCell = nullptr;
    tick();
    Check(g_recorded.calls == 1 && g_recorded.event == 0 && !g_recorded.hasStreamPath &&
              !g_recorded.hasSaveName && !g_recorded.hasAbsolutePath,
          "leaving inGame forwards SessionReset once with null paths");
    tick();
    Check(g_recorded.calls == 1, "staying outside inGame does not repeat SessionReset");
    g_idlerCell = &idlerToken;
    tick();
    Check(g_recorded.calls == 1, "re-entering inGame does not forward SessionReset");
    g_idlerCell = nullptr;
    const int callsBeforeGuard = g_recorded.calls;
    const int guardLinesBefore = CountPluginLines("save guard: cleared at pump tick");
    const unsigned long long guardClearsBefore = saveGuardClearedCount();
    setSaveSerialising(1);
    Check(saveSerialising() == 1, "the guard is set before the tick");
    tick();
    Check(saveSerialising() == 0 && saveGuardClearedCount() == guardClearsBefore + 1,
          "a tick clears a stale save guard and counts the clear");
    Check(g_recorded.calls == callsBeforeGuard + 1 && g_recorded.event == 0,
          "the SessionReset transition forwards on the tick that clears the stale guard");
    const int guardLinesAfterFirst = CountPluginLines("save guard: cleared at pump tick");
    Check(guardLinesAfterFirst <= guardLinesBefore + 1,
          "a stale guard clear logs at most one line");
    setSaveSerialising(1);
    tick();
    Check(saveSerialising() == 0 && saveGuardClearedCount() == guardClearsBefore + 2,
          "a repeated stale guard is cleared and counted");
    Check(CountPluginLines("save guard: cleared at pump tick") == guardLinesAfterFirst,
          "a repeated stale guard clear does not log another line");

    g_worldCell = savedWorld;
    g_idlerCell = savedIdler;
    tick();
    setSaveObserver(savedObserver);
    restoreActiveUserDirectorySource(savedActiveSource);
    Check(observerInstalled() == (savedObserver != nullptr ? 1 : 0),
          "the managed host observer is restored after the native forwarding proof");
    Check(activeUserDirectorySource() == savedActiveSource,
          "the plugin's active user directory source is restored after the seam proof");
}

}  // namespace ck2net_test
