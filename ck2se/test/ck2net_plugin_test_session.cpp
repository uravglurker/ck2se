// POST /game/quit and POST /game/return-to-menu: the two session-control ABI words (190, 191)
// against stand-ins for SDL_PushEvent and the engine quit-to-menu entry.
#include "ck2net_plugin_test_fixture.h"
#include "ck2net_character_internal.h"

namespace ck2net_test {

namespace {

bool SessionLogged(const char* needle) {
    for (const std::string& line : g_logLines) {
        if (line.find(needle) != std::string::npos) return true;
    }
    return false;
}

struct QuitProbe {
    int calls = 0;
    int returnValue = 1;
    bool fault = false;
    std::uint32_t eventType = 0;
    std::uint32_t bytesAfterType = 0xFFFFFFFFu;
};

QuitProbe g_quitProbe;

int __cdecl StandInSdlPushEvent(void* event) {
    ++g_quitProbe.calls;
    if (event != nullptr) {
        const auto* bytes = static_cast<const unsigned char*>(event);
        std::memcpy(&g_quitProbe.eventType, bytes, sizeof(std::uint32_t));
        g_quitProbe.bytesAfterType = 0;
        for (std::size_t index = 4; index < 64; ++index)
            g_quitProbe.bytesAfterType |= bytes[index] != 0 ? 1u : 0u;
    }
    if (g_quitProbe.fault) *reinterpret_cast<volatile int*>(16) = 1;
    return g_quitProbe.returnValue;
}

struct ReturnProbe {
    int calls = 0;
    void* lastIdler = nullptr;
    int order = 0;
    bool fault = false;
};

ReturnProbe g_returnProbe;

void __cdecl StandInReturnToMenu(void* idler) {
    ++g_returnProbe.calls;
    g_returnProbe.lastIdler = idler;
    if (g_returnProbe.fault) *reinterpret_cast<volatile int*>(16) = 1;
    // The real entry writes idler+0x6611 = 1; the stand-in marks the same byte so the argument
    // is proven to be the session idler.
    if (idler != nullptr) ++*reinterpret_cast<unsigned char*>(static_cast<unsigned char*>(idler) + 0x6611);
    g_returnProbe.order = 1;
}

}  // namespace

void RunSessionControlTests() {
    std::printf("\n[session control: POST /game/quit and POST /game/return-to-menu]\n");
    // The engine field is shared with the other direct tests: leave the one they built.
    const ck2net::CharacterEngine savedEngine = ck2net::character_host::g_engine;

    alignas(16) unsigned char world[0x40] = {};
    alignas(16) unsigned char idler[0x6620] = {};
    void* worldCell = nullptr;
    void* idlerCell = nullptr;

    ck2net::CharacterEngine engine{};
    engine.version = ck2net::kCharacterEngineVersion;
    engine.log = &TestLog;
    engine.worldPointerCell = &worldCell;
    engine.idlerPointerCell = &idlerCell;
    engine.sdlPushEvent = reinterpret_cast<void*>(&StandInSdlPushEvent);
    engine.returnToMenu = reinterpret_cast<void*>(&StandInReturnToMenu);
    ck2net::Character_Initialize(engine);
    ck2net::ResetSessionControlState();
    g_quitProbe = QuitProbe{};
    g_returnProbe = ReturnProbe{};
    g_logLines.clear();

    // --- POST /game/quit ----------------------------------------------------------------
    // Phase unknown: the world cell pointer itself is unresolved -> fail closed, no push.
    {
        ck2net::CharacterEngine unknown{};
        unknown.version = ck2net::kCharacterEngineVersion;
        unknown.log = &TestLog;
        unknown.sdlPushEvent = reinterpret_cast<void*>(&StandInSdlPushEvent);
        ck2net::Character_Initialize(unknown);
        ck2net::ResetSessionControlState();
        g_quitProbe = QuitProbe{};
        Check(ck2net::QuitGame(0) == 2 && g_quitProbe.calls == 0,
              "an unresolved world cell answers phase unknown with no arming or push");
        Check(ck2net::QuitGame(1) == 4 && g_quitProbe.calls == 0,
              "a commit with nothing armed answers not armed and pushes nothing");
        ck2net::Character_Initialize(engine);
        ck2net::ResetSessionControlState();
    }

    // Phase checks: launcher (world null), mainMenu (world, no idler), inGame (idler present).
    const int phases[3][2] = {{0, 0}, {1, 0}, {1, 1}};
    const char* phaseNames[3] = {"launcher", "mainMenu", "inGame"};
    for (int index = 0; index < 3; ++index) {
        worldCell = phases[index][0] != 0 ? static_cast<void*>(world) : nullptr;
        idlerCell = phases[index][1] != 0 ? static_cast<void*>(idler) : nullptr;
        ck2net::ResetSessionControlState();
        g_quitProbe = QuitProbe{};
        g_logLines.clear();
        Check(ck2net::QuitGame(0) == 0 && g_quitProbe.calls == 0,
              "arm answers armed and does not push the exit event");
        Check(SessionLogged("clean exit armed on the game thread"),
              "the arm is logged on the game thread");
        Check(SessionLogged(phaseNames[index]), "the arm line names the phase it saw");
        Check(ck2net::QuitGame(0) == 1, "a second arm answers already armed");
        Check(ck2net::QuitGame(1) == 0 && g_quitProbe.calls == 1,
              "commit pushes one event");
        Check(g_quitProbe.eventType == 0x100u,
              "the pushed event is the engine's SDL_QUIT event type 0x100");
        Check(g_quitProbe.bytesAfterType == 0,
              "every field after the event type is zeroed");
        Check(SessionLogged("pushed SDL_QUIT (0x100) through SDL_PushEvent"),
              "the commit is logged");
        Check(ck2net::QuitGame(1) == 4 && g_quitProbe.calls == 1,
              "a second commit with nothing armed answers not armed and pushes nothing");
    }

    // Phase unknown: a world exists but the idler cell is unresolved.
    {
        ck2net::CharacterEngine noIdlerCell = engine;
        noIdlerCell.idlerPointerCell = nullptr;
        ck2net::Character_Initialize(noIdlerCell);
        ck2net::ResetSessionControlState();
        g_quitProbe = QuitProbe{};
        Check(ck2net::QuitGame(0) == 2 && g_quitProbe.calls == 0,
              "a missing idler cell with a live world answers phase unknown");
        ck2net::Character_Initialize(engine);
        ck2net::ResetSessionControlState();
    }

    // Exit signal unresolved: fail closed before arming.
    {
        ck2net::CharacterEngine noSignal = engine;
        noSignal.sdlPushEvent = nullptr;
        ck2net::Character_Initialize(noSignal);
        ck2net::ResetSessionControlState();
        g_quitProbe = QuitProbe{};
        g_logLines.clear();
        Check(ck2net::QuitGame(0) == 3 && g_quitProbe.calls == 0,
              "an unresolved SDL_PushEvent answers exit signal unavailable");
        Check(SessionLogged("SDL_PushEvent did not resolve"), "the refusal is logged");
        Check(ck2net::QuitGame(1) == 4, "no quit can be committed after an unavailable arm");
        ck2net::Character_Initialize(engine);
        ck2net::ResetSessionControlState();
    }

    // Push refused and push faulted: both answer push failed (5).
    {
        worldCell = world;
        idlerCell = idler;
        ck2net::ResetSessionControlState();
        g_quitProbe = QuitProbe{};
        g_quitProbe.returnValue = 0;
        Check(ck2net::QuitGame(0) == 0, "arm before a refused push");
        g_logLines.clear();
        Check(ck2net::QuitGame(1) == 5 && g_quitProbe.calls == 1,
              "SDL_PushEvent refusing the event answers push failed");
        Check(SessionLogged("SDL_PushEvent refused the SDL_QUIT event"),
              "the refused push is logged");
        ck2net::ResetSessionControlState();
        g_quitProbe = QuitProbe{};
        g_quitProbe.fault = true;
        Check(ck2net::QuitGame(0) == 0, "arm before a faulting push");
        g_logLines.clear();
        Check(ck2net::QuitGame(1) == 5 && g_quitProbe.calls == 1,
              "a faulting SDL_PushEvent answers push failed");
        Check(SessionLogged("SDL_PushEvent faulted"), "the faulting push is logged");
        g_quitProbe = QuitProbe{};
        Check(ck2net::QuitGame(-1) == 6 && ck2net::QuitGame(2) == 6 && g_quitProbe.calls == 0,
              "an unknown op answers invalid request and pushes nothing");
    }

    // --- POST /game/return-to-menu --------------------------------------------------------
    {
        ck2net::ResetSessionControlState();
        g_returnProbe = ReturnProbe{};
        worldCell = nullptr;
        idlerCell = nullptr;
        Check(ck2net::ReturnToMenu() == 1 && g_returnProbe.calls == 0,
              "the launcher phase answers launcher and calls nothing");
        worldCell = world;
        Check(ck2net::ReturnToMenu() == 2 && g_returnProbe.calls == 0,
              "the mainMenu phase answers mainMenu and calls nothing");
        ck2net::CharacterEngine unknownWorld = engine;
        unknownWorld.worldPointerCell = nullptr;
        ck2net::Character_Initialize(unknownWorld);
        Check(ck2net::ReturnToMenu() == 3 && g_returnProbe.calls == 0,
              "an unresolved world cell answers phase unknown");
        ck2net::Character_Initialize(engine);

        worldCell = world;
        idlerCell = idler;
        ck2net::ResetSessionControlState();
        g_returnProbe = ReturnProbe{};
        g_logLines.clear();
        Check(ck2net::ReturnToMenu() == 0 && g_returnProbe.calls == 1 &&
                  g_returnProbe.lastIdler == idler,
              "inGame calls the engine quit-to-menu entry with the session idler");
        Check(*reinterpret_cast<unsigned char*>(idler + 0x6611) == 1,
              "the entry wrote idler+0x6611 = 1 (the idler tick's leave-session flag)");
        Check(SessionLogged("called the engine quit-to-menu entry 0x14064ba80"),
              "the request is logged");
        Check(ck2net::ReturnToMenu() == 0 && g_returnProbe.calls == 1,
              "a second request while the first is pending does not call the entry again");

        // A different idler (a reloaded session) is a fresh request.
        alignas(16) unsigned char otherIdler[0x6620] = {};
        idlerCell = otherIdler;
        Check(ck2net::ReturnToMenu() == 0 && g_returnProbe.calls == 2 &&
                  g_returnProbe.lastIdler == otherIdler,
              "a new idler is a fresh return-to-menu request");
        idlerCell = idler;

        // Transition completed: the idler cell clears (the destructor does this); the next
        // inGame session with the same idle address arm is not taken as pending.
        ck2net::ResetSessionControlState();
        idlerCell = idler;
        Check(ck2net::ReturnToMenu() == 0 && g_returnProbe.calls == 3 &&
                  g_returnProbe.lastIdler == idler,
              "reset clears the pending marker so the request can run again");

        // The documented reload flow, with no ResetSessionControlState: return-to-menu
        // completes (the idler cell clears; the route's status poll observes mainMenu) and the
        // reloaded session's idler is allocated at the SAME address. The stale pending pointer
        // must not swallow the next request.
        ck2net::ResetSessionControlState();
        g_returnProbe = ReturnProbe{};
        std::memset(idler, 0, sizeof(idler));
        worldCell = world;
        idlerCell = idler;
        Check(ck2net::ReturnToMenu() == 0 && g_returnProbe.calls == 1,
              "first session requests return-to-menu");
        idlerCell = nullptr;
        int statusValues[10] = {};
        char statusName[16] = {};
        ck2net::GameStatusRead(statusValues, statusName, sizeof(statusName));
        Check(statusValues[0] == 2, "status observes mainMenu after the old idler cell clears");
        std::memset(idler, 0, sizeof(idler));
        idlerCell = idler;
        Check(ck2net::ReturnToMenu() == 0 && g_returnProbe.calls == 2 &&
                  g_returnProbe.lastIdler == idler,
              "a same-address idler after the mainMenu observation is a fresh request");

        // With no status read in between: a new idler at the same address whose leave flag
        // (+0x6611) is still clear is a fresh request, not the pending one.
        g_returnProbe = ReturnProbe{};
        std::memset(idler, 0, sizeof(idler));
        Check(ck2net::ReturnToMenu() == 0 && g_returnProbe.calls == 1 &&
                  g_returnProbe.lastIdler == idler,
              "a same-address idler with idler+0x6611 clear is a fresh request");
        ck2net::ResetSessionControlState();

        // Fault and unresolved entry fail closed.
        g_returnProbe.fault = true;
        g_logLines.clear();
        Check(ck2net::ReturnToMenu() == 4, "a faulting quit-to-menu entry answers unavailable");
        Check(SessionLogged("quit-to-menu entry 0x14064ba80 faulted"), "the fault is logged");
        g_returnProbe = ReturnProbe{};
        ck2net::CharacterEngine noEntry = engine;
        noEntry.returnToMenu = nullptr;
        ck2net::Character_Initialize(noEntry);
        ck2net::ResetSessionControlState();
        g_logLines.clear();
        Check(ck2net::ReturnToMenu() == 4 && g_returnProbe.calls == 0,
              "an unresolved quit-to-menu entry answers unavailable with no call");
        Check(SessionLogged("quit-to-menu entry 0x14064ba80 did not resolve"),
              "the unresolved entry is logged");
        ck2net::Character_Initialize(engine);
        ck2net::ResetSessionControlState();
    }

    worldCell = nullptr;
    idlerCell = nullptr;
    ck2net::ResetSessionControlState();
    ck2net::character_host::g_engine = savedEngine;
}

}  // namespace ck2net_test
