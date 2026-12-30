// The on_action table, the listeners, re-entry and a throwing body.
#include "ck2net_plugin_test_fixture.h"

namespace ck2net_test {

FakeAction g_onBirthAction;
FakeAction g_onDeathAction;
FakeAction g_onYearlyAction;
FakeAction g_longNameAction;
FakeAction g_longNameOtherAction;

// The append target: the same layout COnAction::Fire reads, with the events vector at +0x60.
struct FakeActionWithEvents {
    unsigned char prefix[0x10];
    std::string name;
    unsigned char middle[0x60 - 0x30];
    std::vector<void*> events;
};
static_assert(offsetof(FakeActionWithEvents, events) == 0x60,
              "the action's events vector is at +0x60");

FakeActionWithEvents g_onListAction;
volatile int g_listFireCalls = 0;
void* g_listLastFired = nullptr;
int g_actionManagerMarker = 0;

// The plugin's action wiring in the harness resolves its manager and name lookup through
// StubLookup: an "on_birth" lookup answers the action layout with an events vector at +0x60.
void* __cdecl StandInManagedActionManager() { return &g_actionManagerMarker; }

void* __cdecl StandInActionAwareFind(void* dictionary, void* nameString) {
    if (dictionary == &g_actionManagerMarker) {
        if (nameString == nullptr) return nullptr;
        const std::string* name = static_cast<const std::string*>(nameString);
        if (*name == "on_birth") return &g_onListAction;
        return nullptr;
    }
    return StandInOpinionModifierFind(dictionary, nameString);
}

int __cdecl StandInPushEvent(void* vector, void* event) {
    static_cast<std::vector<void*>*>(vector)->push_back(event);
    return 1;
}

int __cdecl StandInPushEventFail(void* vector, void* event) {
    (void)vector;
    (void)event;
    return 0;
}

void StandInFireOne(void* event) {
    ++g_listFireCalls;
    g_listLastFired = event;
}

int g_actionMarker = 0x5A;
volatile int g_actionLookupCalls = 0;
volatile int g_actionBodyCalls = 0;
volatile int g_actionBody2Calls = 0;
volatile int g_actionOriginalCalls = 0;
volatile int g_actionOriginalAfterBody = -1;
volatile int g_actionReentrantCalls = 0;
volatile int g_actionFaultCalls = 0;
volatile int g_actionCppThrowCalls = 0;
void* g_actionLastCharacter = nullptr;
std::string g_actionLastName;
int g_actionReleases = 0;

void* StandInActionLookup(const char* name) {
    ++g_actionLookupCalls;
    if (name == nullptr) return nullptr;
    if (std::strcmp(name, "on_birth") == 0) return &g_onBirthAction;
    if (std::strcmp(name, "on_death") == 0) return &g_onDeathAction;
    if (std::strcmp(name, "on_yearly_pulse") == 0) return &g_onYearlyAction;
    if (std::strcmp(name, "on_list") == 0) return &g_onListAction;
    if (std::strcmp(name, "on_acquire_nickname") == 0) return &g_longNameAction;
    return nullptr;
}

void* StandInActionResolve(void* context) {
    (void)context;
    return &g_actionMarker;
}

volatile int g_actionFaultResolverCalls = 0;
void* FaultingActionResolve(void* context) {
    (void)context;
    ++g_actionFaultResolverCalls;
    RaiseException(0xC0000005u, 0, 0, nullptr);
    return nullptr;
}

void StandInActionOriginal(void* action, void* context) {
    (void)action;
    (void)context;
    ++g_actionOriginalCalls;
    g_actionOriginalAfterBody = g_actionBodyCalls + g_actionBody2Calls;
}

void __cdecl StandInActionBody(void* character, void* value, void* state) {
    (void)state;
    ++g_actionBodyCalls;
    g_actionLastCharacter = character;
    g_actionLastName = value != nullptr ? static_cast<const char*>(value) : "";
}

void __cdecl StandInActionBody2(void* character, void* value, void* state) {
    (void)character;
    (void)value;
    (void)state;
    ++g_actionBody2Calls;
}

void __cdecl ReentrantActionBody(void* character, void* value, void* state) {
    (void)character;
    (void)value;
    (void)state;
    ++g_actionReentrantCalls;
    Ck2NetAction_Fire(&g_onYearlyAction, nullptr);
}

void __cdecl FaultingActionBody(void* character, void* value, void* state) {
    (void)character;
    (void)value;
    (void)state;
    ++g_actionFaultCalls;
    RaiseException(0xC0000005u, 0, 0, nullptr);
}

void __cdecl CppThrowingActionBody(void* character, void* value, void* state) {
    (void)character;
    (void)value;
    (void)state;
    ++g_actionCppThrowCalls;
    throw 7;
}

void StandInActionRelease(void* state) {
    (void)state;
    ++g_actionReleases;
}

int CountLogLines(const char* needle) {
    int count = 0;
    for (const std::string& line : g_logLines) {
        if (line.find(needle) != std::string::npos) ++count;
    }
    return count;
}

void RunActionTests() {
    std::printf("\n[on_action: stand-in action table]\n");
    g_onBirthAction.name = "on_birth";
    g_onDeathAction.name = "on_death";
    g_onYearlyAction.name = "on_yearly_pulse";
    g_onListAction.name = "on_list";
    g_longNameAction.name = "on_acquire_nickname";
    g_longNameOtherAction.name = "on_acquire_nickname_other";

    Ck2NetActionEngine engine{};
    engine.version = CK2NET_ACTION_API_VERSION;
    engine.lookup = &StandInActionLookup;
    engine.resolveScope = &StandInActionResolve;
    engine.log = &TestLog;
    engine.pushBack = &StandInPushEvent;
    engine.original = &StandInActionOriginal;
    Check(Ck2NetAction_Initialize(&engine) == CK2NET_ACTION_BOUND,
          "the action module binds a stand-in action table");
    Check(Ck2NetAction_LiveCount() == 0, "a fresh module has no listener");

    // The action's own events list: the entry lands after the parse's resolved entries, in the
    // vector COnAction::Fire walks (+0x60), and a walk of that vector fires it.
    void* parsedEvent = reinterpret_cast<void*>(static_cast<std::intptr_t>(0xA1));
    void* appendedEvent = reinterpret_cast<void*>(static_cast<std::intptr_t>(0xA2));
    g_onListAction.events.clear();
    g_onListAction.events.push_back(parsedEvent);
    g_logLines.clear();
    Check(Ck2NetAction_AddEvent("on_list", appendedEvent) == 1,
          "an event is appended to the action's own list");
    Check(g_onListAction.events.size() == 2 && g_onListAction.events[0] == parsedEvent &&
              g_onListAction.events[1] == appendedEvent,
          "the appended event follows the parsed entry in the vector at +0x60");
    g_listFireCalls = 0;
    g_listLastFired = nullptr;
    for (void* event : g_onListAction.events) StandInFireOne(event);
    Check(g_listFireCalls == 2 && g_listLastFired == appendedEvent,
          "a walk of the list fires the appended event");
    Check(CountLogLines("gained an event") == 1, "the append is one log line");
    Check(Ck2NetAction_AddEvent("on_typo", appendedEvent) == 0,
          "an unknown action refuses the append");
    Check(g_onListAction.events.size() == 2, "a refusal changes no list");
    Check(Ck2NetAction_AddEvent("on_list", nullptr) == 0,
          "an empty event refuses the append");

    // The adapter's byte is trusted: a push that did not append must not be reported as one.
    engine.pushBack = &StandInPushEventFail;
    g_onListAction.events.clear();
    g_onListAction.events.push_back(parsedEvent);
    g_logLines.clear();
    Check(Ck2NetAction_AddEvent("on_list", appendedEvent) == 0,
          "a push_back that did not append refuses the add");
    Check(g_onListAction.events.size() == 1 && g_onListAction.events[0] == parsedEvent,
          "the refused append changes no list");
    Check(CountLogLines("did not append") == 1, "the refusal is one line");
    engine.pushBack = &StandInPushEvent;

    g_actionBodyCalls = 0;
    g_actionOriginalCalls = 0;
    Ck2NetAction_Fire(&g_onBirthAction, nullptr);
    Check(g_actionBodyCalls == 0 && g_actionOriginalCalls == 1,
          "with no listener the fire goes straight to the original");

    g_logLines.clear();
    g_actionLookupCalls = 0;
    Check(Ck2NetAction_Register("boredom", "on_typo", reinterpret_cast<void*>(&StandInActionBody),
                                reinterpret_cast<void*>(static_cast<std::intptr_t>(0x1)),
                                &StandInActionRelease) == 0,
          "an unknown action name is refused at Configure");
    Check(g_actionLookupCalls == 1, "the name was looked up once, at Configure");
    Check(CountLogLines("on_typo") == 1, "the unknown name is one line");
    Check(Ck2NetAction_LiveCount() == 0, "a refused name stores no listener");

    g_logLines.clear();
    g_actionBodyCalls = 0;
    g_actionOriginalCalls = 0;
    g_actionOriginalAfterBody = -1;
    g_actionLastCharacter = nullptr;
    Check(Ck2NetAction_Register("boredom", "on_birth", reinterpret_cast<void*>(&StandInActionBody),
                                reinterpret_cast<void*>(static_cast<std::intptr_t>(0x11)),
                                &StandInActionRelease) == 1,
          "a known action name is registered");
    Ck2NetAction_Fire(&g_onBirthAction, reinterpret_cast<void*>(static_cast<std::intptr_t>(0x1234)));
    Check(g_actionBodyCalls == 1, "the body ran once for the fire");
    Check(g_actionLastCharacter == &g_actionMarker,
          "the body ran with the action's scope");
    Check(g_actionLastName == "on_birth", "the body was told its action name");
    Check(g_actionOriginalCalls == 1, "the original ran once");
    Check(g_actionOriginalAfterBody == 1, "the original ran after the body");

    g_actionBodyCalls = 0;
    g_actionBody2Calls = 0;
    g_actionOriginalCalls = 0;
    Check(Ck2NetAction_Register("orchard", "on_birth", reinterpret_cast<void*>(&StandInActionBody2),
                                reinterpret_cast<void*>(static_cast<std::intptr_t>(0x22)),
                                &StandInActionRelease) == 1,
          "a second listener on the same action is registered");
    Check(Ck2NetAction_LiveCount() == 2, "two listeners are live");
    Ck2NetAction_Fire(&g_onBirthAction, nullptr);
    Check(g_actionBodyCalls == 1 && g_actionBody2Calls == 1,
          "both listeners ran for one fire");
    Check(g_actionOriginalCalls == 1, "the original still ran once");

    const int lookupsBeforeFire = g_actionLookupCalls;
    Ck2NetAction_Fire(&g_onBirthAction, nullptr);
    Check(g_actionLookupCalls == lookupsBeforeFire, "the fire path never looks a name up");

    Check(g_longNameAction.name.size() > 15 && g_longNameAction.name.capacity() >= 16,
          "the long name is heap-backed, so the heap branch runs");
    g_actionBodyCalls = 0;
    g_actionOriginalCalls = 0;
    Check(Ck2NetAction_Register("boredom", "on_acquire_nickname",
                                reinterpret_cast<void*>(&StandInActionBody), nullptr,
                                nullptr) == 1,
          "a long action name is registered");
    Ck2NetAction_Fire(&g_longNameAction, nullptr);
    Check(g_actionBodyCalls == 1 && g_actionLastName == "on_acquire_nickname",
          "the heap-backed name matches and the body runs");
    g_actionBodyCalls = 0;
    g_actionOriginalCalls = 0;
    Ck2NetAction_Fire(&g_longNameOtherAction, nullptr);
    Check(g_actionBodyCalls == 0 && g_actionOriginalCalls == 1,
          "a heap-backed name that does not match calls no body and still trampolines");

    FakeAction nameless{};
    g_logLines.clear();
    g_actionBodyCalls = 0;
    g_actionBody2Calls = 0;
    g_actionOriginalCalls = 0;
    Ck2NetAction_Fire(&nameless, nullptr);
    Check(g_actionBodyCalls == 0 && g_actionBody2Calls == 0,
          "an empty action name calls no body");
    Check(g_actionOriginalCalls == 1, "an unreadable name still trampolines");
    Check(CountLogLines("cannot be read") == 1, "the unreadable name is one warning line");
    Ck2NetAction_Fire(nullptr, nullptr);
    Check(g_actionOriginalCalls == 2, "a null action still trampolines");
    Check(CountLogLines("cannot be read") == 1, "a second unreadable fire does not repeat the line");

    engine.resolveScope = &FaultingActionResolve;
    g_actionFaultResolverCalls = 0;
    g_actionBodyCalls = 0;
    g_actionBody2Calls = 0;
    g_actionLastCharacter = reinterpret_cast<void*>(static_cast<std::intptr_t>(0x1));
    g_actionOriginalCalls = 0;
    Ck2NetAction_Fire(&g_onBirthAction, nullptr);
    Check(g_actionFaultResolverCalls == 1, "the faulting resolver was entered");
    Check(g_actionBodyCalls == 1 && g_actionBody2Calls == 1,
          "both on_birth listeners still ran with an empty scope");
    Check(g_actionLastCharacter == nullptr,
          "the body received an empty character, not a guessed one");
    Check(g_actionOriginalCalls == 1, "a resolver fault still runs the original once");
    engine.resolveScope = &StandInActionResolve;
    g_actionBodyCalls = 0;
    g_actionBody2Calls = 0;
    g_actionOriginalCalls = 0;
    Ck2NetAction_Fire(&g_onBirthAction, nullptr);
    Check(g_actionBodyCalls == 1 && g_actionBody2Calls == 1 && g_actionOriginalCalls == 1,
          "the fire after a resolver fault is normal");

    g_logLines.clear();
    g_actionFaultCalls = 0;
    g_actionCppThrowCalls = 0;
    g_actionOriginalCalls = 0;
    Check(Ck2NetAction_Register("orchard", "on_death", reinterpret_cast<void*>(&FaultingActionBody),
                                nullptr, nullptr) == 1,
          "a faulting body registers");
    Check(Ck2NetAction_Register("orchard", "on_death", reinterpret_cast<void*>(&CppThrowingActionBody),
                                nullptr, nullptr) == 1,
          "a native-C++-throwing body registers");
    Ck2NetAction_Fire(&g_onDeathAction, nullptr);
    Check(g_actionFaultCalls == 1, "the faulting body was entered");
    Check(g_actionCppThrowCalls == 1, "the native-C++-throwing body was entered");
    Check(g_actionOriginalCalls == 1, "a throwing body still lets the original run");
    Check(CountLogLines("action body failed") == 2, "each failure is one line naming the action");
    Check(CountLogLines("native C++ exception") == 1, "the native C++ throw is named as such");
    Check(CountLogLines("exception 0x") == 1, "the SEH fault keeps its exception code");

    g_logLines.clear();
    g_actionReentrantCalls = 0;
    g_actionOriginalCalls = 0;
    Check(Ck2NetAction_Register("orchard", "on_yearly_pulse",
                                reinterpret_cast<void*>(&ReentrantActionBody), nullptr,
                                nullptr) == 1,
          "a re-entrant body registers");
    Ck2NetAction_Fire(&g_onYearlyAction, nullptr);
    Check(g_actionReentrantCalls == Ck2NetAction_MaxDepth(),
          "re-entry stops at the depth cap");
    Check(g_actionOriginalCalls == Ck2NetAction_MaxDepth() + 1,
          "the original still runs at every level");

    Check(Ck2NetAction_LiveCount() == 6, "six listeners are live");
    Check(Ck2NetAction_Shutdown() == CK2NET_ACTION_BOUND, "the module shuts down");
    Check(g_actionReleases == 2, "only the two states with a release callback were released");
    Check(Ck2NetAction_LiveCount() == 0, "shutdown drops every listener");
}

}  // namespace ck2net_test
