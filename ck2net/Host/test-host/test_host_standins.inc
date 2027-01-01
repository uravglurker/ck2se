
    constexpr int kTestHostGrowBase = 128 * 1024;

    // Grow-retry knob for a reader stand-in: the first call reports a need of base (past every
    // reader's initial buffer) and the next needs 37 bytes more. A host that retries once at the
    // reported size misses the second need; the grow loop's 25% headroom absorbs it.
    struct TestHostGrowProbe
    {
        int base = 0;
        int calls = 0;

        void Reset()
        {
            base = 0;
            calls = 0;
        }

        bool Refuse(int capacity, int* outWrittenBytes)
        {
            if (base <= 0 || calls >= 2) return false;
            const int need = calls == 0 ? base : base + 37;
            ++calls;
            if (capacity >= need) return false;
            if (outWrittenBytes != nullptr) *outWrittenBytes = need;
            return true;
        }
    };

    struct Registration
    {
        std::string name;
        int valueKind = 0;
        void* body = nullptr;
        void* state = nullptr;
        bool live = false;
    };

    std::vector<Registration> g_triggers;
    std::vector<Registration> g_effects;

    struct DecisionRegistration
    {
        std::string name;
        int section = 0;
        std::string filter;
        std::string aiTargetFilter;
        std::string buttonName;
        bool live = false;
    };
    std::vector<DecisionRegistration> g_decisions;

    struct EventRegistration
    {
        std::string name;
        bool live = false;
    };
    std::vector<EventRegistration> g_events;

    // SetEventImmediate attaches one container at event+0xE0 and the fire path runs it before it
    // reads the option vector (0x1406CE130#L153-L163): the engine has no table and no cap here,
    // so this is an unbounded vector. It exists only so the stand-in can find an event's body at
    // FireEvent.
    struct EventImmediate
    {
        std::string name;
        void* body = nullptr;
        void* state = nullptr;
    };
    std::vector<EventImmediate> g_eventImmediates;
    int g_eventImmediateCalls = 0;
    int g_eventImmediateRefusals = 0;
    int g_roundTripOk = 0;
    int g_roundTripFailed = 0;
    bool g_goodFixtureSeen = false;

    int g_loudLogs = 0;
    int g_errorLogs = 0;
    int g_baseReadCalls = 0;
    std::mutex g_logMutex;
    std::vector<std::string> g_logLines;
    std::vector<int> g_logLevels;

    // The character every registered body is called with when the harness exercises it; a real
    // one is installed after the modifier fixture runs and before any mod loads.
    void* FakeCharacter = reinterpret_cast<void*>(static_cast<uintptr_t>(0x1000));

    // The stand-in world's two live characters and the dead one the character vector still lists:
    // ById refuses the dead id, as the engine's by-id registry does.
    void* const FakeWorldCharacterA = reinterpret_cast<void*>(static_cast<uintptr_t>(0x600D));
    void* const FakeWorldCharacterB = reinterpret_cast<void*>(static_cast<uintptr_t>(0x6011));
    constexpr int kWorldDeadCharacterId = 4244;

    void Say(const char* format, ...)
    {
        va_list arguments;
        va_start(arguments, format);
        std::vfprintf(stdout, format, arguments);
        va_end(arguments);
        std::fflush(stdout);
    }

    void ReportBaseCheck(const char* what, int ok)
    {
        Say("[base] %s %s\n", ok != 0 ? "ok  " : "FAIL", what);
    }

    void ReportModifierCheck(const char* what, int ok)
    {
        Say("[modifier] %s %s\n", ok != 0 ? "ok  " : "FAIL", what);
    }

    void ReportModifierProviderCheck(const char* what, int ok)
    {
        Say("[modifier provider] %s %s\n", ok != 0 ? "ok  " : "FAIL", what);
    }

    void ReportModifierSourceCheck(const char* what, int ok)
    {
        Say("[modifier source] %s %s\n", ok != 0 ? "ok  " : "FAIL", what);
    }

    void ReportModifierInvalidateCheck(const char* what, int ok)
    {
        Say("[modifier invalidation] %s %s\n", ok != 0 ? "ok  " : "FAIL", what);
    }

    int Fail(const char* format, ...)
    {
        va_list arguments;
        va_start(arguments, format);
        std::fputs("[test-host] FAILED: ", stdout);
        std::vfprintf(stdout, format, arguments);
        std::fputc('\n', stdout);
        va_end(arguments);
        std::fflush(stdout);
        return 6;
    }

    void SayLog(int level, const unsigned char* text, int length)
    {
        if (level >= 1)
            ++g_loudLogs;
        if (level == 2)
            ++g_errorLogs;

        std::string message(reinterpret_cast<const char*>(text), static_cast<size_t>(length));
        size_t start = 0;
        while (true)
        {
            size_t end = message.find('\n', start);
            std::string line = end == std::string::npos
                ? message.substr(start)
                : message.substr(start, end - start);
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            {
                std::lock_guard<std::mutex> lock(g_logMutex);
                g_logLines.push_back(line);
                g_logLevels.push_back(level);
            }
            std::printf("[log %d] %s\n", level, line.c_str());
            if (end == std::string::npos)
                break;
            start = end + 1;
        }
        std::fflush(stdout);
    }

    bool LogHasLineContaining(const std::string& needle)
    {
        std::lock_guard<std::mutex> lock(g_logMutex);
        for (const std::string& line : g_logLines)
            if (line.find(needle) != std::string::npos)
                return true;
        return false;
    }

    int CountLogLinesContaining(const std::string& needle)
    {
        std::lock_guard<std::mutex> lock(g_logMutex);
        int count = 0;
        for (const std::string& line : g_logLines)
            if (line.find(needle) != std::string::npos)
                ++count;
        return count;
    }

    int CountLogLinesContainingAtLevel(const std::string& needle, int level)
    {
        std::lock_guard<std::mutex> lock(g_logMutex);
        int count = 0;
        for (size_t index = 0; index < g_logLines.size() && index < g_logLevels.size(); ++index)
            if (g_logLevels[index] == level && g_logLines[index].find(needle) != std::string::npos)
                ++count;
        return count;
    }

    std::string FirstLogLineContaining(const std::string& needle)
    {
        std::lock_guard<std::mutex> lock(g_logMutex);
        for (const std::string& line : g_logLines)
            if (line.find(needle) != std::string::npos)
                return line;
        return std::string();
    }

    void Record(const char* kind, std::vector<Registration>& list, const char* name,
                int valueKind, void* body, void* state)
    {
        Registration registration;
        registration.name = name != nullptr ? name : "?";
        registration.valueKind = valueKind;
        registration.body = body;
        registration.state = state;
        list.push_back(registration);
        Say("[reg %s] %s kind=%d body=%p state=%p\n", kind, registration.name.c_str(),
            valueKind, body, state);
    }

    unsigned char __cdecl StubRegisterTriggerOverride(const char* name, int wrap, void* body,
                                                      void* state)
    {
        Say("[reg trigger override] %s wrap=%d body=%p state=%p\n", name != nullptr ? name : "?",
            wrap, body, state);
        return 0;
    }

    unsigned char __cdecl StubRegisterEffectOverride(const char* name, int wrap, void* body,
                                                     void* state)
    {
        Say("[reg effect override] %s wrap=%d body=%p state=%p\n", name != nullptr ? name : "?",
            wrap, body, state);
        return 0;
    }

    unsigned char __cdecl StubCallOriginalTrigger() { return 0; }

    void __cdecl StubCallOriginalEffect() {}

    unsigned char __cdecl StubRegisterTrigger(const char* name, int valueKind, void* body,
                                              void* state)
    {
        if (name != nullptr && std::strcmp(name, "good_is_bored") == 0) g_goodFixtureSeen = true;
        Record("trigger", g_triggers, name, valueKind, body, state);
        return 1;
    }

    bool g_holdingEffectRegistered = false;
    unsigned char __cdecl StubRegisterEffect(const char* name, int valueKind, void* body,
                                             void* state)
    {
        Record("effect", g_effects, name, valueKind, body, state);
        if (name != nullptr && std::strcmp(name, "good_holding_effects") == 0)
            g_holdingEffectRegistered = true;
        return 1;
    }

    unsigned char __cdecl StubRegisterAction(const char* name, void* body, void* state)
    {
        Say("[reg action] %s body=%p state=%p\n", name != nullptr ? name : "?", body, state);
        return 1;
    }

    // The plugin's own contract (ck2net/Plugin/ck2net_event.cpp ValidateEventRequest): a
    // description key is required only when the window opens (hide_window not set), no option is
    // legal only when the window never opens, and one text key per declared option is required; a
    // title is optional. A stand-in more permissive than the plugin lets a port the game would
    // refuse pass here, and a stricter one fails a port the game accepts.
    bool RefuseEventRegistration(const char* name, const char* desc, int hideWindow,
                                 const EventOptionSpec* options, int optionCount)
    {
        const char* eventName = name != nullptr ? name : "?";
        if (hideWindow == 0 && (desc == nullptr || desc[0] == '\0'))
        {
            Say("[reg event] %s refused: its window opens and it has no description key\n",
                eventName);
            return true;
        }
        // A hidden event may declare no option: the engine's loader only warns about a visible one
        // (0x1406CC5B0#L661-L680) and the fire path runs the immediate either way
        // (0x1406CE130#L153-L166). The visible refusal below is the plugin's policy, not the
        // game's: the engine opens a window with no row to click (0x1406EAA00#L1627-L1674). Mirror
        // it here or a port the plugin refuses passes this run.
        if (optionCount < 1 && hideWindow == 0)
        {
            Say("[reg event] %s refused: its window opens with no option to close it\n", eventName);
            return true;
        }
        for (int index = 0; index < optionCount; ++index)
        {
            if (options == nullptr || options[index].text == nullptr ||
                options[index].text[0] == '\0')
            {
                Say("[reg event] %s refused: option %d has no text key\n", eventName, index + 1);
                return true;
            }
        }
        return false;
    }

    int g_eventsWithoutTitle = 0;
    std::vector<std::string> g_eventsWithoutTitleNames;
    // The events a mod registered here, so the route fire's stand-in resolves a real name.
    struct HostRegisteredEvent
    {
        std::string name;
        int id;
    };
    std::vector<HostRegisteredEvent> g_hostRegisteredEvents;
    int g_hostEventNextId = 2000000;
    // The windowless desc-less events that reached the table, in order: a .txt event that declares
    // neither is legal, and the fixture names one to prove the port did not invent a desc.
    std::vector<std::string> g_windowlessNamesWithoutDesc;
    // The windowless events that reached the table with no option at all, in order: puer.1000,
    // puer.1002 and puer.1055 declare none, and the fixture names all three.
    std::vector<std::string> g_windowlessNamesWithoutOptions;

    unsigned char __cdecl StubRegisterEvent(const char* name, const char* title, const char* desc,
                                            void* triggerBody, void* triggerState, int hideWindow,
                                            const EventOptionSpec* options, int optionCount)
    {
        if (RefuseEventRegistration(name, desc, hideWindow, options, optionCount))
            return 0;
        if (title == nullptr || title[0] == '\0') {
            ++g_eventsWithoutTitle;
            g_eventsWithoutTitleNames.push_back(name != nullptr ? name : "?");
        }
        if (hideWindow != 0 && (desc == nullptr || desc[0] == '\0'))
            g_windowlessNamesWithoutDesc.push_back(name != nullptr ? name : "?");
        if (hideWindow != 0 && optionCount < 1)
            g_windowlessNamesWithoutOptions.push_back(name != nullptr ? name : "?");
        Say("[reg event] %s title=%s desc=%s trigger=%p/%p hide_window=%d options=%d\n",
            name != nullptr ? name : "?", title != nullptr ? title : "?",
            desc != nullptr ? desc : "?", triggerBody, triggerState, hideWindow, optionCount);
        g_events.push_back(EventRegistration{name != nullptr ? name : "?", false});
        if (name != nullptr)
            g_hostRegisteredEvents.push_back(HostRegisteredEvent{name, g_hostEventNextId++});
        for (int index = 0; options != nullptr && index < optionCount; ++index)
        {
            Say("[reg event option] %d text=%s body=%p state=%p trigger=%p/%p\n", index + 1,
                options[index].text != nullptr ? options[index].text : "?", options[index].body,
                options[index].state, options[index].triggerBody, options[index].triggerState);
        }
        return 1;
    }


    int g_namespacesDeclared = 0;
    int g_preservedRegistrations = 0;

    // The derived <namespace>.<ordinal> name of every preserved-id registration, in order.
    std::vector<std::string> g_preservedNames;

    // What SetEventTime was handed for each event, in order: the registration's MTTH hand-off.
    struct EventTimeRecord
    {
        std::string name;
        int kind = 0;
        int days = 0;
    };
    std::vector<EventTimeRecord> g_eventTimes;

    int g_preservedNameMismatch = 0;

    constexpr int kStubNamespaceBase = 1000000;
    int __cdecl StubRegisterEventNamespace(const char* name)
    {
        Say("[reg namespace] %s -> %d\n", name != nullptr ? name : "?", kStubNamespaceBase);
        ++g_namespacesDeclared;
        return kStubNamespaceBase;
    }

    unsigned char __cdecl StubRegisterEventAt(const char* name, const char* namespaceName,
                                              int ordinal, const char* title, const char* desc,
                                              void* triggerBody, void* triggerState,
                                              int hideWindow, const EventOptionSpec* options,
                                              int optionCount)
    {
        if (RefuseEventRegistration(name, desc, hideWindow, options, optionCount))
            return 0;
        Say("[reg event at] %s %s.%d options=%d -> 1\n", name != nullptr ? name : "?",
            namespaceName != nullptr ? namespaceName : "?", ordinal, optionCount);
        const std::string expected = std::string(namespaceName != nullptr ? namespaceName : "?") +
                                     "." + std::to_string(ordinal);
        if (name == nullptr || expected != name)
            ++g_preservedNameMismatch;
        if (title == nullptr || title[0] == '\0') {
            ++g_eventsWithoutTitle;
            g_eventsWithoutTitleNames.push_back(expected);
        }
        if (hideWindow != 0 && (desc == nullptr || desc[0] == '\0'))
            g_windowlessNamesWithoutDesc.push_back(name != nullptr ? name : "?");
        if (hideWindow != 0 && optionCount < 1)
            g_windowlessNamesWithoutOptions.push_back(name != nullptr ? name : "?");
        (void)triggerBody;
        (void)triggerState;
        g_preservedNames.push_back(expected);
        g_hostRegisteredEvents.push_back(
            HostRegisteredEvent{expected, kStubNamespaceBase + ordinal});
        ++g_preservedRegistrations;
        return 1;
    }

    int g_fireEventCalls = 0;
    int g_fireStubDepth = 0;
    int g_fireFromDefaultSeen = 0;
    void* g_fireFromDefaultCharacter = nullptr;
    int g_fireEventFromCalls = 0;
    void* g_fireEventFromLastFrom = nullptr;
    unsigned char __cdecl StubFireEvent(const char* name, void* character)
    {
        Say("[table] FireEvent(%s, %p) -> 1 (no engine in this harness)\n",
            name != nullptr ? name : "?", character);
        ++g_fireEventCalls;
        if (name != nullptr && std::strcmp(name, "good_from_default") == 0)
        {
            g_fireFromDefaultSeen = 1;
            g_fireFromDefaultCharacter = character;
        }
        if (name == nullptr || g_fireStubDepth >= 4) return 1;
        for (const EventImmediate& immediate : g_eventImmediates)
        {
            if (immediate.name != name) continue;
            auto body = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(immediate.body);
            if (body == nullptr) return 1;
            ++g_eventImmediateCalls;
            ++g_fireStubDepth;
            body(character, nullptr, immediate.state);
            --g_fireStubDepth;
            return 1;
        }
        return 1;
    }

    unsigned char __cdecl StubFireEventFrom(const char* name, void* character, void* from)
    {
        Say("[table] FireEventFrom(%s, %p, from=%p) -> 1 (no engine in this harness)\n",
            name != nullptr ? name : "?", character, from);
        ++g_fireEventFromCalls;
        g_fireEventFromLastFrom = from;
        return 1;
    }

    struct DelayedFire
    {
        std::string name;
        int days = 0;
        int random = 0;
    };
    std::vector<DelayedFire> g_delayedFires;
    bool g_negativeDelayLogged = false;
    bool g_goodModifierFailed = false;
    bool g_goodCustomModifierFailed = false;
    int g_goodCustomModifierOk = 0;
    bool g_goodDynamicModifierFailed = false;
    int g_goodDynamicModifierOk = 0;
    bool g_goodTargetFailed = false;
    // The good fixture's `AddVariable("boredom", 1)` is a script-unit write: the table must see 1 * 1000.
    int g_addVariableCalls = 0;
    int g_addVariableValue = 0;
    std::string g_addVariableName;

    unsigned char __cdecl StubFireEventDelayed(const char* name, void* character, int days,
                                               int random)
    {
        Say("[table] FireEventDelayed(%s, %p, days=%d, random=%d) -> 1\n",
            name != nullptr ? name : "?", character, days, random);
        g_delayedFires.push_back(DelayedFire{name != nullptr ? name : "?", days, random});
        return 1;
    }

    struct SavedTarget
    {
        std::string name;
        int kind = 1;             // the scope kind the entry's slot names: 1 character, 2 title, 3 province
        void* object = nullptr;   // a character or title object, or a province id as the pointer
    };
    SavedTarget g_savedTargets[8];
    int g_savedTargetCount = 0;
    int g_savedTargetCalls = 0;
    int g_resolvedTargetCalls = 0;
    bool g_targetRefusedNameLogged = false;

    // A stand-in slot so the typed reads have an entry to answer that no fixture saved, named by
    // the fixture that reads it.
    void SeedSavedTarget(const char* name, int kind, void* object)
    {
        if (name == nullptr || g_savedTargetCount >= 8) return;
        SavedTarget& entry = g_savedTargets[g_savedTargetCount++];
        entry.name = name;
        entry.kind = kind;
        entry.object = object;
    }

    unsigned char __cdecl StubSaveEventTarget(void* object, const char* name, int kind)
    {
        Say("[table] SaveEventTarget(%p, %s, kind %d) -> 1\n", object,
            name != nullptr ? name : "?", kind);
        ++g_savedTargetCalls;
        const std::string key = name != nullptr ? name : "";
        for (int index = 0; index < g_savedTargetCount; ++index)
        {
            if (g_savedTargets[index].name == key)
            {
                g_savedTargets[index].kind = kind;
                g_savedTargets[index].object = object;
                return 1;
            }
        }
        if (g_savedTargetCount < 8)
        {
            g_savedTargets[g_savedTargetCount].name = key;
            g_savedTargets[g_savedTargetCount].kind = kind;
            g_savedTargets[g_savedTargetCount].object = object;
            ++g_savedTargetCount;
        }
        return 1;
    }

    void* __cdecl StubResolveEventTarget(void* character, const char* name, int* outKind)
    {
        ++g_resolvedTargetCalls;
        if (outKind != nullptr) *outKind = 0;
        const std::string key = name != nullptr ? name : "";
        for (int index = 0; index < g_savedTargetCount; ++index)
        {
            if (g_savedTargets[index].name == key)
            {
                if (outKind != nullptr) *outKind = g_savedTargets[index].kind;
                Say("[table] ResolveEventTarget(%p, %s) -> %p kind %d\n", character,
                    key.c_str(), g_savedTargets[index].object, g_savedTargets[index].kind);
                return g_savedTargets[index].object;
            }
        }
        Say("[table] ResolveEventTarget(%p, %s) -> (none)\n", character, key.c_str());
        return nullptr;
    }

    unsigned char __cdecl StubRegisterDecision(const char* name, void* potentialBody,
                                               void* potentialState, void* allowBody,
                                               void* allowState, void* effectBody,
                                               void* effectState)
    {
        Say("[reg decision] %s potential=%p/%p allow=%p/%p effect=%p/%p\n",
            name != nullptr ? name : "?", potentialBody, potentialState, allowBody, allowState,
            effectBody, effectState);
        DecisionRegistration decision;
        decision.name = name != nullptr ? name : "?";
        decision.section = 10914;  // DecisionSection.Decisions
        g_decisions.push_back(decision);
        return 1;
    }

    void* const FakeVassalA = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3100));
    void* const FakeVassalB = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3108));

    // The three characters the building-clause check drives: the ruler FROM answers, the holding
    // character FROMFROM answers, and a third so the holder comparison can answer no. Each has its
    // own id, because a handle's Id is the engine id and the clause compares ids.
    void* const FakeRuler = reinterpret_cast<void*>(static_cast<uintptr_t>(0x4000));
    void* const FakeHolding = reinterpret_cast<void*>(static_cast<uintptr_t>(0x4008));
    void* const FakeOtherCharacter = reinterpret_cast<void*>(static_cast<uintptr_t>(0x4010));
    void* g_rulerCharacter = nullptr;
    void* g_fromfromCharacter = nullptr;
    void* g_kingdomHolder = nullptr;
    // The title the ScopeFromfromTitle entry answers: the FROMFROM scope's own title, which on a
    // non-capital building is not the capital_holding link's title.
    void* g_fromfromTitle = nullptr;
    // The primary title CharacterPrimaryTitle answers for FakeCharacter; null (unlanded) by default.
    void* g_primaryTitleAnswer = nullptr;
    int g_tierAnswer = 3;
    int g_provinceTechAnswer = 3;
    // The context province the ScopeProvince entry answers, and when set only that province has
    // a level - so a check can tell the clause read the context's own province and not the capital.
    int g_scopeProvinceAnswer = 42;
    bool g_scopeProvinceOnly = false;

    int __cdecl StubGetId(void* character)
    {
        if (character != nullptr && character == g_rulerCharacter) return 7001;
        if (character != nullptr && character == g_fromfromCharacter) return 7002;
        if (character != nullptr && character == g_kingdomHolder) return 7003;
        if (character != nullptr && character == FakeWorldCharacterB) return 4243;
        return 4242;
    }
    unsigned char __cdecl StubIsValid(void*) { return 1; }
    int __cdecl StubGetAge(void*) { return 42; }
    int __cdecl StubCharacterName(void* character, char* buffer, int capacity)
    {
        if (buffer != nullptr && capacity > 0) buffer[0] = '\0';
        if (buffer == nullptr || capacity <= 0) return -1;
        if (character == nullptr) return 0;
        const char* name = character == g_rulerCharacter ? "Ranulf"
                           : character == g_kingdomHolder ? "Olaf"
                                                          : "John";
        const int length = static_cast<int>(std::strlen(name));
        if (length >= capacity) return -1;
        std::memcpy(buffer, name, static_cast<size_t>(length) + 1);
        return length;
    }
    int __cdecl StubGetPiety(void*) { return 10; }
    long long __cdecl StubGetWealth(void*) { return 100LL << 15; }
    int __cdecl StubGetPrestige(void*) { return 500; }
    unsigned char __cdecl StubIsLanded(void*) { return 0; }
    unsigned char __cdecl StubInCommand(void*) { return 0; }

    int __cdecl StubGetLearning(void*) { return 12; }
    int __cdecl StubGetMartial(void*) { return 9; }
    int __cdecl StubGetDiplomacy(void*) { return 14; }
    int __cdecl StubGetStewardship(void*) { return 6; }
    int __cdecl StubGetIntrigue(void*) { return 4; }
    int __cdecl StubGetTier(void*) { return g_tierAnswer; }
    unsigned char g_inheritSeen = 0;
    int g_inheritDays = 0;
    std::string g_holdingEffectsLine;
    unsigned char __cdecl StubHasLaw(void*, const char* name)
    {
        Say("[table] HasLaw(%s) -> 0\n", name);
        return 0;
    }

    int __cdecl StubTraitSet(void*, int index, int* outId)
    {
        if (index == 0 && outId != nullptr) *outId = 7;
        if (index == 1 && outId != nullptr) *outId = 12;
        return 2;
    }

    void __cdecl StubRemoveTrait(void*, const char* name)
    {
        Say("[table] RemoveTrait(%s)\n", name);
    }

    int __cdecl StubReligionOf(void*, int kind, int* outId, void** outObject, void** outGroup)
    {
        if (outId != nullptr) *outId = 4;
        if (outObject != nullptr) *outObject = reinterpret_cast<void*>(&StubReligionOf);
        if (outGroup != nullptr) *outGroup = reinterpret_cast<void*>(&StubReligionOf);
        Say("[table] ReligionOf(kind %d)\n", kind);
        return 1;
    }

    int __cdecl StubReligionName(void*, int nameKind, char* buffer, int capacity)
    {
        const char* name = nameKind == 1 ? "christian" : "catholic";
        if (buffer == nullptr || capacity <= 0)
            return -1;
        const int length = static_cast<int>(std::strlen(name));
        const int written = length < capacity - 1 ? length : capacity - 1;
        std::memcpy(buffer, name, static_cast<size_t>(written));
        buffer[written] = '\0';
        return written;
    }

    int __cdecl StubReligionNamed(const char* name, int nameKind, void** outObject)
    {
        const char* expected = nameKind == 1 ? "christian" : "catholic";
        const bool found = name != nullptr && std::strcmp(name, expected) == 0;
        if (outObject != nullptr)
            *outObject = found ? reinterpret_cast<void*>(&StubReligionNamed) : nullptr;
        Say("[table] ReligionNamed(%s, %d) -> %d\n", name != nullptr ? name : "", nameKind,
            found ? 1 : 0);
        return found ? 1 : 0;
    }

    int __cdecl StubCultureOf(void*, void** outObject)
    {
        if (outObject != nullptr) *outObject = reinterpret_cast<void*>(&StubCultureOf);
        Say("[table] CultureOf\n");
        return 1;
    }

    int __cdecl StubCultureName(void*, char* buffer, int capacity)
    {
        const char* name = "greek";
        if (buffer == nullptr || capacity <= 0)
            return -1;
        const int length = static_cast<int>(std::strlen(name));
        const int written = length < capacity - 1 ? length : capacity - 1;
        std::memcpy(buffer, name, static_cast<size_t>(written));
        buffer[written] = '\0';
        return written;
    }

    int __cdecl StubCultureNamed(const char* name, void** outObject)
    {
        const bool found = name != nullptr && std::strcmp(name, "greek") == 0;
        if (outObject != nullptr)
            *outObject = found ? reinterpret_cast<void*>(&StubCultureNamed) : nullptr;
        Say("[table] CultureNamed(%s) -> %d\n", name != nullptr ? name : "", found ? 1 : 0);
        return found ? 1 : 0;
    }

    unsigned char __cdecl StubHasTrait(void*, const char* name)
    {
        Say("[table] HasTrait(%s) -> 0\n", name);
        return 0;
    }

    unsigned char __cdecl StubHasFlag(void*, const char* name)
    {
        Say("[table] HasFlag(%s) -> 0\n", name);
        return 0;
    }

    unsigned char __cdecl StubHasGlobalFlag(const char* name)
    {
        Say("[table] HasGlobalFlag(%s) -> 0\n", name);
        return 0;
    }

    void __cdecl StubSetGlobalFlag(const char* name)
    {
        Say("[table] SetGlobalFlag(%s)\n", name);
    }

    void __cdecl StubClearGlobalFlag(const char* name)
    {
        Say("[table] ClearGlobalFlag(%s)\n", name);
    }

    unsigned char __cdecl StubHasVariable(void*, const char* name)
    {
        Say("[table] HasVariable(%s) -> 0\n", name);
        return 0;
    }

    int __cdecl StubGetVariable(void*, const char* name)
    {
        Say("[table] GetVariable(%s) -> 0\n", name);
        return 0;
    }

    void __cdecl StubAddVariable(void*, const char* name, int value)
    {
        Say("[table] AddVariable(%s, %d)\n", name, value);
        g_addVariableCalls += 1;
        g_addVariableValue = value;
        g_addVariableName = name == nullptr ? "" : name;
    }

    void __cdecl StubSetVariable(void*, const char* name, int value)
    {
        Say("[table] SetVariable(%s, %d)\n", name, value);
    }

    void __cdecl StubAddTrait(void*, const char* name) { Say("[table] AddTrait(%s)\n", name); }
    void __cdecl StubSetFlag(void*, const char* name) { Say("[table] SetFlag(%s)\n", name); }
    void __cdecl StubClearFlag(void*, const char* name) { Say("[table] ClearFlag(%s)\n", name); }
    void __cdecl StubSetWealth(void*, double value) { Say("[table] SetWealth(%g)\n", value); }

    int __cdecl StubOpinionOf(void*, void*) { return INT_MIN; }
    int __cdecl StubRandom(void*, int minimum, int maximum) { return (minimum + maximum) / 2; }

    unsigned char __cdecl StubCheck(void*, const char* text)
    {
        Say("[table] Check(%s) -> 0\n", text);
        return 0;
    }

    void __cdecl StubDo(void*, const char* text) { Say("[table] Do(%s)\n", text); }
    void* __cdecl StubRoot(void*) { return nullptr; }
    void* __cdecl StubFrom(void*) { return g_rulerCharacter; }
    void* __cdecl StubPrev(void*) { return nullptr; }
    int __cdecl StubScopeProvince(void*) { return g_scopeProvinceAnswer; }
    void* __cdecl StubScopeFromfromTitle(void*) { return g_fromfromTitle; }

    void* const FakeLiege = reinterpret_cast<void*>(static_cast<uintptr_t>(0x2000));
    // The three title records, declared here because a scope link answers one: the capital
    // holding is the kingdom title (TitleId 1).
    void* const FakeTitleCounty = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3000));
    void* const FakeTitleKingdom = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3008));
    void* const FakeTitleEmpire = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3010));
    int g_scopeLinks = 0;
    int g_scopeLinksResolved = 0;

    int __cdecl StubScopeLink(void* character, const char* key, void** outObject, int* outKind)
    {
        if (outObject != nullptr)
            *outObject = nullptr;
        if (outKind != nullptr)
            *outKind = 0;
        ++g_scopeLinks;
        Say("[table] ScopeLink(%p, %s)\n", character, key != nullptr ? key : "?");
        if (character == nullptr || key == nullptr)
            return -1;

        if (std::strcmp(key, "liege") == 0)
        {
            ++g_scopeLinksResolved;
            if (outObject != nullptr)
                *outObject = FakeLiege;
            if (outKind != nullptr)
                *outKind = 1; // ScopeKind.Character
            return 1;
        }
        if (std::strcmp(key, "family_palace") == 0)
        {
            ++g_scopeLinksResolved;
            if (outObject != nullptr)
                *outObject = FakeTitleEmpire;
            if (outKind != nullptr)
                *outKind = 2; // ScopeKind.Title
            return 1;
        }
        if (std::strcmp(key, "capital") == 0)
        {
            ++g_scopeLinksResolved;
            if (outObject != nullptr)
                *outObject = reinterpret_cast<void*>(static_cast<uintptr_t>(42));
            if (outKind != nullptr)
                *outKind = 3; // ScopeKind.Province, the id as the handle
            return 1;
        }
        if (std::strcmp(key, "capital_holding") == 0)
        {
            ++g_scopeLinksResolved;
            if (outObject != nullptr)
                *outObject = FakeTitleKingdom;
            if (outKind != nullptr)
                *outKind = 2; // ScopeKind.Title
            return 1;
        }
        if (std::strcmp(key, "fromfrom") == 0)
        {
            if (g_fromfromCharacter == nullptr)
                return 0;
            ++g_scopeLinksResolved;
            if (outObject != nullptr)
                *outObject = g_fromfromCharacter;
            if (outKind != nullptr)
                *outKind = 1; // ScopeKind.Character
            return 1;
        }
        if (std::strcmp(key, "no_liege") == 0)
            return 0;
        return -1;
    }


    void* const FakeChild = reinterpret_cast<void*>(static_cast<uintptr_t>(0x3200));
    void* const g_fakeTitles[3] = {FakeTitleCounty, FakeTitleKingdom, FakeTitleEmpire};
    void* const g_fakeVassals[2] = {FakeVassalA, FakeVassalB};
    void* const g_fakeSiblings[2] = {FakeVassalA, FakeVassalB};
    void* const g_fakeChildren[1] = {FakeChild};

    void* const FakeProvinceId = reinterpret_cast<void*>(static_cast<uintptr_t>(7));
    void* const g_fakeDemesneProvinces[1] = {FakeProvinceId};

    void SeedTargetStandIns()
    {
        SeedSavedTarget("good_target_title", 2, FakeTitleCounty);
        SeedSavedTarget("good_target_province", 3, FakeProvinceId);
        // Kind 5 carries no object: the real entry answers null and the kind, the read is empty.
        SeedSavedTarget("good_target_object", 5, nullptr);
    }

    int __cdecl StubContainerCount(void*, int container)
    {
        switch (container)
        {
        case 0: return 3;  // Titles
        case 1: return 2;  // Vassals
        case 2: return 1;  // Children
        case 3: return 0;  // Courtiers
        case 4: return 1;  // DemesneProvinces: the one county title
        case 5: return 2;  // Siblings
        default: return -1;
        }
    }

    int __cdecl StubContainerStep(void*, int container, int index, void** outElement)
    {
        if (outElement != nullptr)
            *outElement = nullptr;
        void* const* elements = nullptr;
        int count = StubContainerCount(nullptr, container);
        switch (container)
        {
        case 0: elements = g_fakeTitles; break;
        case 1: elements = g_fakeVassals; break;
        case 2: elements = g_fakeChildren; break;
        case 4: elements = g_fakeDemesneProvinces; break;
        case 5: elements = g_fakeSiblings; break;
        default: return count;
        }
        if (index >= 0 && index < count && outElement != nullptr)
            *outElement = elements[index];
        return count;
    }

    int __cdecl StubTitleRank(void* title)
    {
        if (title == FakeTitleCounty) return 2;
        if (title == FakeTitleKingdom) return 4;
        if (title == FakeTitleEmpire) return 5;
        return 0;
    }

    int __cdecl StubTitleProvince(void* title)
    {
        return title == FakeTitleCounty ? 7 : 0;
    }

    unsigned char __cdecl StubSetEffectTooltip(const char* name, int optionIndex, int shape,
                                               const char* textKey)
    {
        Say("[reg tooltip] %s %s shape=%d key=%s\n", name != nullptr ? name : "?",
            optionIndex < 0 ? "decision" : "option",
            shape, textKey != nullptr ? textKey : "-");
        if (optionIndex >= 0)
            Say("[reg tooltip] option index %d\n", optionIndex);
        return 1;
    }

    struct StatementNodeRecord {
        int kind;
        int children;
        bool hasBody;
        std::string textKey;
    };
    struct StatementCallRecord {
        std::string name;
        int optionIndex;
        std::vector<StatementNodeRecord> nodes;
    };
    std::vector<StatementCallRecord> g_statementCalls;

    unsigned char __cdecl StubSetEffectStatements(const char* name, int optionIndex,
                                                  const EffectStatementSpec* statements,
                                                  int count)
    {
        StatementCallRecord call;
        call.name = name != nullptr ? name : "?";
        call.optionIndex = optionIndex;
        for (int index = 0; index < count; ++index) {
            StatementNodeRecord node;
            node.kind = statements[index].kind;
            node.children = statements[index].children;
            node.hasBody = statements[index].body != nullptr;
            node.textKey = statements[index].textKey != nullptr ? statements[index].textKey : "";
            call.nodes.push_back(node);
        }
        g_statementCalls.push_back(call);
        Say("[reg statements] %s %s nodes=%d\n", name != nullptr ? name : "?",
            optionIndex < 0 ? "decision" : "option", count);
        return 1;
    }

    // The title the TitleHasBuilding stand-in answers with, and the buildings it holds.
    void* g_buildingHasTitle = nullptr;
    std::vector<std::string> g_buildingHasNames;

    // The holding the add/remove_building stubs write, and the names its vector holds - the same
    // list StubTitleHasBuilding reads, so the member's write and the trigger's read agree.
    void* g_holdingTitle = nullptr;
    std::vector<std::string> g_holdingBuildings;

    unsigned char __cdecl StubTitleHasBuilding(void* title, const char* name)
    {
        bool has = false;
        // The same list the add/remove stubs write: the trigger and the effect read one vector.
        if (title != nullptr && name != nullptr && title == g_holdingTitle) {
            for (const std::string& held : g_holdingBuildings) {
                if (held == name) has = true;
            }
        }
        if (title != nullptr && name != nullptr && title == g_buildingHasTitle) {
            for (const std::string& held : g_buildingHasNames) {
                if (held == name) has = true;
            }
        }
        Say("[table] TitleHasBuilding(%p, %s) -> %u\n", title, name != nullptr ? name : "?",
            has ? 1u : 0u);
        return has ? 1 : 0;
    }

    unsigned char __cdecl StubMarried(void* character)
    {
        Say("[table] Married(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubSameSex(void* character, void* other)
    {
        Say("[table] SameSex(character %d, other %d) -> 0\n", character != nullptr ? 1 : 0,
            other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubOppositeSex(void* character, void* other)
    {
        Say("[table] OppositeSex(character %d, other %d) -> 0\n",
            character != nullptr ? 1 : 0, other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubAi(void* character)
    {
        const unsigned char answer = character == FakeVassalA ? 0 : 1;
        Say("[table] Ai(character %d) -> %u\n", character != nullptr ? 1 : 0,
            static_cast<unsigned>(answer));
        return answer;
    }

    unsigned char __cdecl StubHasHeresies(void* character)
    {
        Say("[table] HasHeresies(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubHasDlc(void* character, const char* name)
    {
        Say("[table] HasDlc(character %d, %s) -> 0\n", character != nullptr ? 1 : 0,
            name != nullptr ? name : "?");
        return 0;
    }

    unsigned char __cdecl StubHasGameRule(void* character, const char* rule, const char* option)
    {
        Say("[table] HasGameRule(character %d, %s, %s) -> 0\n", character != nullptr ? 1 : 0,
            rule != nullptr ? rule : "?", option != nullptr ? option : "?");
        return 0;
    }

    unsigned char __cdecl StubIsFriend(void* character, void* other)
    {
        Say("[table] IsFriend(character %d, other %d) -> 0\n", character != nullptr ? 1 : 0,
            other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsRival(void* character, void* other)
    {
        Say("[table] IsRival(character %d, other %d) -> 0\n", character != nullptr ? 1 : 0,
            other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsSibling(void* character, void* other)
    {
        Say("[table] IsSibling(character %d, other %d) -> 0\n", character != nullptr ? 1 : 0,
            other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsLiegeOrAbove(void* character, void* other)
    {
        Say("[table] IsLiegeOrAbove(character %d, other %d) -> 0\n", character != nullptr ? 1 : 0,
            other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsAtLocation(void* character, int province)
    {
        Say("[table] IsAtLocation(character %d, province %d) -> 0\n",
            character != nullptr ? 1 : 0, province);
        return 0;
    }

    unsigned char __cdecl StubIsAlive(void* character)
    {
        Say("[table] IsAlive(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsPowerfulVassal(void* character)
    {
        Say("[table] IsPowerfulVassal(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    int __cdecl StubLocationProvince(void* character)
    {
        Say("[table] LocationProvince(character %d) -> -1\n", character != nullptr ? 1 : 0);
        return -1;
    }

    unsigned char __cdecl StubIsLover(void* character, void* other)
    {
        Say("[table] IsLover(character %d, other %d) -> 0\n", character != nullptr ? 1 : 0,
            other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsFemale(void* character)
    {
        Say("[table] IsFemale(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsPatrician(void* character)
    {
        Say("[table] IsPatrician(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsHeretic(void* character)
    {
        Say("[table] IsHeretic(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsCloseRelative(void* character, void* other)
    {
        Say("[table] IsCloseRelative(character %d, other %d) -> 0\n",
            character != nullptr ? 1 : 0, other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubIsMotherOf(void* character, void* other)
    {
        Say("[table] IsMotherOf(character %d, other %d) -> 0\n", character != nullptr ? 1 : 0,
            other != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubHasMinorTitle(void* character, const char* name)
    {
        Say("[table] HasMinorTitle(character %d, %s) -> 0\n", character != nullptr ? 1 : 0,
            name != nullptr ? name : "?");
        return 0;
    }

    unsigned char __cdecl StubHasJobTitle(void* character, const char* name)
    {
        Say("[table] HasJobTitle(character %d, %s) -> 0\n", character != nullptr ? 1 : 0,
            name != nullptr ? name : "?");
        return 0;
    }

    unsigned char __cdecl StubHasPlot(void* character, const char* name)
    {
        Say("[table] HasPlot(character %d, %s) -> 0\n", character != nullptr ? 1 : 0,
            name != nullptr ? name : "?");
        return 0;
    }

    int __cdecl StubNumOfCountTitles(void* character)
    {
        Say("[table] NumOfCountTitles(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubPrisoner(void* character)
    {
        Say("[table] Prisoner(character %d) -> 0\n", character != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubAddFertility(void* character, int milli)
    {
        Say("[table] AddFertility(character %d, %d) -> 0\n", character != nullptr ? 1 : 0, milli);
        return 0;
    }

    unsigned char __cdecl StubAddMilitaryTechPoints(void* character, int milli)
    {
        Say("[table] AddMilitaryTechPoints(character %d, %d) -> 0\n",
            character != nullptr ? 1 : 0, milli);
        return 0;
    }

    unsigned char __cdecl StubAddEconomyTechPoints(void* character, int milli)
    {
        Say("[table] AddEconomyTechPoints(character %d, %d) -> 0\n",
            character != nullptr ? 1 : 0, milli);
        return 0;
    }

    unsigned char __cdecl StubAddCultureTechPoints(void* character, int milli)
    {
        Say("[table] AddCultureTechPoints(character %d, %d) -> 0\n",
            character != nullptr ? 1 : 0, milli);
        return 0;
    }

    unsigned char __cdecl StubDeath(void* character, const char* reason, void* killer)
    {
        Say("[table] Death(character %d, reason %s, killer %d) -> 0\n",
            character != nullptr ? 1 : 0, reason != nullptr ? reason : "?", killer != nullptr ? 1 : 0);
        return 0;
    }

    unsigned char __cdecl StubGiveNickname(void* character, const char* name)
    {
        Say("[table] GiveNickname(character %d, %s) -> 0\n",
            character != nullptr ? 1 : 0, name != nullptr ? name : "?");
        return 0;
    }

    unsigned char __cdecl StubAddProvinceModifier(int provinceId, const char* name, int days)
    {
        Say("[table] AddProvinceModifier(%d, %s, %d) -> 0\n", provinceId,
            name != nullptr ? name : "?", days);
        return 0;
    }

    unsigned char __cdecl StubRemoveProvinceModifier(int provinceId, const char* name)
    {
        Say("[table] RemoveProvinceModifier(%d, %s) -> 0\n", provinceId,
            name != nullptr ? name : "?");
        return 0;
    }

    unsigned char __cdecl StubTitleAddBuilding(void* title, const char* name)
    {
        if (title == nullptr || name == nullptr) return 0;
        g_holdingTitle = title;
        for (const std::string& held : g_holdingBuildings) {
            if (held == name) return 0;
        }
        g_holdingBuildings.emplace_back(name);
        Say("[table] TitleAddBuilding(%s) -> 1\n", name);
        return 1;
    }

    unsigned char __cdecl StubTitleRemoveBuilding(void* title, const char* name)
    {
        if (title == nullptr || name == nullptr) return 0;
        g_holdingTitle = title;
        for (std::size_t index = 0; index < g_holdingBuildings.size(); ++index) {
            if (g_holdingBuildings[index] == name) {
                g_holdingBuildings.erase(g_holdingBuildings.begin() + index);
                Say("[table] TitleRemoveBuilding(%s) -> 1\n", name);
                return 1;
            }
        }
        Say("[table] TitleRemoveBuilding(%s) -> 0\n", name);
        return 0;
    }

    int g_imprisonCalls = 0;
    unsigned char __cdecl StubCharacterImprison(void* character)
    {
        if (character == nullptr) return 0;
        ++g_imprisonCalls;
        Say("[table] CharacterImprison -> 1\n");
        return 1;
    }

    int g_scaledWealthCalls = 0;
    int g_scaledWealthThousandths = 0;
    unsigned char __cdecl StubScaledWealth(void* character, int thousandths)
    {
        if (character == nullptr) return 0;
        ++g_scaledWealthCalls;
        g_scaledWealthThousandths = thousandths;
        Say("[table] ScaledWealth(%d) -> 1\n", thousandths);
        return 1;
    }

    int g_scaledWealthIsCalls = 0;
    int g_scaledWealthIsThousandths = 0;
    unsigned char __cdecl StubScaledWealthIs(void* character, int thousandths)
    {
        if (character == nullptr) return 0;
        ++g_scaledWealthIsCalls;
        g_scaledWealthIsThousandths = thousandths;
        Say("[table] ScaledWealthIs(%d) -> 1\n", thousandths);
        return 1;
    }

    unsigned char __cdecl StubAddActionEvent(const char* action, const char* event)
    {
        if (action == nullptr || event == nullptr) return 0;
        Say("[table] AddActionEvent(%s, %s) -> 1\n", action, event);
        return 1;
    }

    // The society clauses: this file is the host-side stand-in only. No fixture calls the three
    // entries, so nothing here proves their marshalling; what the host run does prove is the
    // 1144-byte mirror and the bind log ("Ck2NetHost_Version -> 61").
    unsigned char __cdecl StubSocietyMemberOf(void* character, const char* society)
    {
        if (character == nullptr || society == nullptr) return 0;
        Say("[table] SocietyMemberOf(%s) -> 1\n", society);
        return 1;
    }

    int __cdecl StubSocietyRank(void* character)
    {
        if (character == nullptr) return -1;
        Say("[table] SocietyRank() -> 2\n");
        return 2;
    }

    unsigned char __cdecl StubSocietyRankIs(void* character, const char* society, int rank)
    {
        if (character == nullptr || society == nullptr) return 0;
        Say("[table] SocietyRankIs(%s, %d) -> 1\n", society, rank);
        return 1;
    }

    // The province culture/religion reads and the two writers: stand-ins only, so the host run proves
    // the 1232-byte mirror and the bind log ("Ck2NetHost_Version -> 68"), not the marshalling.
    int __cdecl StubProvinceCulture(int provinceId, void** outObject)
    {
        if (outObject != nullptr) *outObject = nullptr;
        if (provinceId <= 0) return 0;
        Say("[table] ProvinceCulture(%d) -> 0\n", provinceId);
        return 0;
    }

    int __cdecl StubProvinceReligion(int provinceId, int* outId, void** outObject, void** outGroup)
    {
        if (outId != nullptr) *outId = -1;
        if (outObject != nullptr) *outObject = nullptr;
        if (outGroup != nullptr) *outGroup = nullptr;
        if (provinceId <= 0) return 0;
        Say("[table] ProvinceReligion(%d) -> 0\n", provinceId);
        return 0;
    }

    unsigned char __cdecl StubSetCulture(void* character, void* culture)
    {
        if (character == nullptr || culture == nullptr) return 0;
        Say("[table] SetCulture -> 1\n");
        return 1;
    }

    unsigned char __cdecl StubSetReligion(void* character, void* religion)
    {
        if (character == nullptr || religion == nullptr) return 0;
        Say("[table] SetReligion -> 1\n");
        return 1;
    }

    unsigned char __cdecl StubAbdicate(void* character, unsigned char value)
    {
        if (character == nullptr) return 0;
        Say("[table] Abdicate(%u) -> 1\n", static_cast<unsigned>(value));
        return 1;
    }

    unsigned char __cdecl StubBanish(void* character)
    {
        if (character == nullptr) return 0;
        Say("[table] Banish -> 1\n");
        return 1;
    }

    unsigned char __cdecl StubRegisterDecisionScoped(const char* name, void*, void*, void*, void*,
                                                     void*, void*,
                                                     const DecisionScopeSpec* spec)
    {
        if (name == nullptr || spec == nullptr) return 0;
        Say("[table] RegisterDecisionScoped(%s, section=%d, filter=%s) -> 1\n",
            name, spec->sectionToken, spec->filter != nullptr ? spec->filter : "");
        DecisionRegistration decision;
        decision.name = name;
        decision.section = spec->sectionToken;
        decision.filter = spec->filter != nullptr ? spec->filter : "";
        decision.aiTargetFilter = spec->aiTargetFilter != nullptr ? spec->aiTargetFilter : "";
        g_decisions.push_back(decision);
        return 1;
    }

    unsigned char __cdecl StubAddModifierInherit(void* character, const char* name, int days,
                                                 unsigned char hidden, unsigned char inherit)
    {
        if (character == nullptr || name == nullptr) return 0;
        Say("[table] AddModifierInherit(%s, days %d, hidden %u, inherit %u)\n", name, days,
            static_cast<unsigned>(hidden), static_cast<unsigned>(inherit));
        g_inheritSeen = inherit;
        g_inheritDays = days;
        return 1;
    }

    int __cdecl StubProvinceTechLevel(int provinceId, const char* name)
    {
        if (provinceId <= 0 || name == nullptr) return -1;
        if (std::strcmp(name, "TECH_CONSTRUCTION") != 0 &&
            std::strcmp(name, "TECH_CITY_CONSTRUCTION") != 0)
            return -1;
        if (g_scopeProvinceOnly && provinceId != g_scopeProvinceAnswer) return 0;
        return g_provinceTechAnswer;
    }

    void* __cdecl StubCreateCharacter(void* character, const ck2net::CreateCharacterSpec* spec)
    {
        Say("[table] CreateCharacter(character %d, spec %d) -> no character\n",
            character != nullptr ? 1 : 0, spec != nullptr ? 1 : 0);
        return nullptr;
    }

    unsigned char __cdecl StubSetEventImmediate(const char* name, void* body, void* state)
    {
        const char* eventName = name != nullptr ? name : "?";
        if (name == nullptr || name[0] == '\0')
        {
            ++g_eventImmediateRefusals;
            Say("[table] SetEventImmediate(%s, body %d, state %d) -> 0 (an event immediate was "
                "set without a name)\n",
                eventName, body != nullptr ? 1 : 0, state != nullptr ? 1 : 0);
            return 0;
        }
        if (body == nullptr || state == nullptr)
        {
            ++g_eventImmediateRefusals;
            Say("[table] SetEventImmediate(%s, body %d, state %d) -> 0 (an immediate needs a "
                "body and its state)\n",
                eventName, body != nullptr ? 1 : 0, state != nullptr ? 1 : 0);
            return 0;
        }
        const std::string key = name;
        bool registered = false;
        for (const HostRegisteredEvent& event : g_hostRegisteredEvents)
        {
            if (event.name == key)
            {
                registered = true;
                break;
            }
        }
        if (!registered)
        {
            ++g_eventImmediateRefusals;
            Say("[table] SetEventImmediate(%s, body 1, state 1) -> 0 (event %s declares an "
                "immediate before it is registered)\n",
                eventName, eventName);
            return 0;
        }
        for (const EventImmediate& immediate : g_eventImmediates)
        {
            if (immediate.name == key)
            {
                ++g_eventImmediateRefusals;
                Say("[table] SetEventImmediate(%s, body 1, state 1) -> 0 (event %s already has "
                    "an immediate - the second is refused)\n",
                    eventName, eventName);
                return 0;
            }
        }
        g_eventImmediates.push_back(EventImmediate{key, body, state});
        Say("[table] SetEventImmediate(%s, body 1, state 1) -> 1\n", eventName);
        return 1;
    }

    int g_titleGetCalls = 0;

    void* __cdecl StubCharacterPrimaryTitle(void* character)
    {
        if (character != nullptr && character == FakeCharacter) return g_primaryTitleAnswer;
        return nullptr;
    }

    int __cdecl StubTitleGet(int id, void** outTitle)
    {
        ++g_titleGetCalls;
        if (outTitle == nullptr) return 0;
        *outTitle = nullptr;
        if (id == 0) *outTitle = FakeTitleCounty;
        else if (id == 1) *outTitle = FakeTitleKingdom;
        else if (id == 2) *outTitle = FakeTitleEmpire;
        Say("[table] TitleGet(%d) -> %d\n", id, *outTitle != nullptr ? 1 : 0);
        return *outTitle != nullptr ? 1 : 0;
    }

    int __cdecl StubTitleName(void* title, char* buffer, int capacity)
    {
        if (buffer == nullptr || capacity <= 0) return -1;
        const char* name = title == FakeTitleCounty    ? "Mopsouest\xc3\xad" "a"
                           : title == FakeTitleKingdom ? "J\xc3\xbclich"
                                                       : nullptr;
        if (name == nullptr) return -1;
        const int length = static_cast<int>(std::strlen(name));
        if (length >= capacity) return -1;
        std::memcpy(buffer, name, static_cast<size_t>(length) + 1);
        return length;
    }

    int __cdecl StubTitleId(void* title)
    {
        if (title == FakeTitleCounty) return 0;
        if (title == FakeTitleKingdom) return 1;
        if (title == FakeTitleEmpire) return 2;
        return -1;
    }

    void* __cdecl StubTitleHolder(void* title)
    {
        if (title == FakeTitleCounty || title == FakeTitleEmpire)
            return reinterpret_cast<void*>(static_cast<uintptr_t>(0x1000));
        if (title == FakeTitleKingdom) return g_kingdomHolder;
        return nullptr;
    }

    int __cdecl StubTraitNamed(const char*, int* outId, void** outTrait)
    {
        if (outId != nullptr) *outId = -1;
        if (outTrait != nullptr) *outTrait = nullptr;
        return 0;
    }

    unsigned char __cdecl StubHasTraitId(void*, int) { return 0; }

    int __cdecl StubReligionId(void*) { return -1; }

    int __cdecl StubWorldSourceStep(int source, int index, int* outId)
    {
        static const int kCharacters[3] = {4242, 4243, kWorldDeadCharacterId};
        static const int kProvinces[1] = {7};  // FakeProvinceId
        static const int kTitles[3] = {0, 1, 2};  // the ids StubTitleGet resolves
        const int* ids = nullptr;
        int count = 0;
        if (source == 0)
        {
            ids = kCharacters;
            count = 3;
        }
        else if (source == 1)
        {
            ids = kProvinces;
            count = 1;
        }
        else if (source == 2)
        {
            ids = kTitles;
            count = 3;
        }
        if (outId != nullptr)
            *outId = ids != nullptr && index >= 0 && index < count ? ids[index] : -1;
        return count;
    }

    int __cdecl StubWorldSourceCount(int source, const char*)
    {
        return StubWorldSourceStep(source, -1, nullptr);
    }

    int __cdecl StubCharacterById(int id, void** outCharacter)
    {
        void* resolved = nullptr;
        if (id == 4242)
            resolved = FakeWorldCharacterA;
        else if (id == 4243)
            resolved = FakeWorldCharacterB;
        else if (id > 0 && id != kWorldDeadCharacterId)
            resolved = FakeWorldCharacterA;
        if (outCharacter != nullptr)
            *outCharacter = resolved;
        return resolved != nullptr ? 1 : 0;
    }

    // Explicit character scope stand-ins: the harness records the character, the route's mod
    // attribution and the matching pop token without building a real evaluation context.
    int g_characterScopePushCalls = 0;
    int g_characterScopePopCalls = 0;
    void* g_characterScopeLastCharacter = nullptr;
    std::string g_characterScopeLastMod;
    void* g_characterScopeLastPushToken = nullptr;
    void* g_characterScopeLastPopToken = nullptr;
    int g_characterScopeTokenSerial = 0;

    void* __cdecl StubPushCharacterScope(void* character, const char* modId)
    {
        ++g_characterScopePushCalls;
        g_characterScopeLastCharacter = character;
        g_characterScopeLastMod = modId != nullptr ? modId : "";
        if (character == nullptr)
        {
            g_characterScopeLastPushToken = nullptr;
            return nullptr;
        }
        void* token = reinterpret_cast<void*>(
            static_cast<uintptr_t>(0x5C0BE000) + static_cast<uintptr_t>(++g_characterScopeTokenSerial));
        g_characterScopeLastPushToken = token;
        Say("[table] PushCharacterScope(%p, %s) -> %p\n", character,
            g_characterScopeLastMod.c_str(), token);
        return token;
    }

    void __cdecl StubPopCharacterScope(void* token)
    {
        ++g_characterScopePopCalls;
        g_characterScopeLastPopToken = token;
        Say("[table] PopCharacterScope(%p)\n", token);
    }

    // No event object exists here, so the write is accepted and nothing is written.
    unsigned char __cdecl StubSetEventVisuals(const char* name, const char* picture,
                                              const char* border)
    {
        Say("[table] SetEventVisuals(%s, %s, %s) -> 1\n", name != nullptr ? name : "?",
            picture != nullptr ? picture : "none", border != nullptr ? border : "none");
        return 1;
    }

    unsigned char __cdecl StubSetDecisionIcon(const char* name, const char* icon)
    {
        Say("[table] SetDecisionIcon(%s, %s) -> 1\n", name != nullptr ? name : "?",
            icon != nullptr ? icon : "none");
        return 1;
    }

    unsigned char __cdecl StubSetDecisionFields(const char* name, const char* filter,
                                                const char* aiTargetFilter,
                                                const char* buttonName)
    {
        Say("[table] SetDecisionFields(%s, %s, %s, %s) -> 1\n", name != nullptr ? name : "?",
            filter != nullptr ? filter : "none",
            aiTargetFilter != nullptr ? aiTargetFilter : "none",
            buttonName != nullptr ? buttonName : "none");
        if (name == nullptr) return 0;
        for (DecisionRegistration& decision : g_decisions)
        {
            if (decision.name != name) continue;
            if (filter != nullptr && filter[0] != '\0') decision.filter = filter;
            if (aiTargetFilter != nullptr && aiTargetFilter[0] != '\0')
                decision.aiTargetFilter = aiTargetFilter;
            if (buttonName != nullptr && buttonName[0] != '\0')
                decision.buttonName = buttonName;
            return 1;
        }
        return 0;
    }

    unsigned char __cdecl StubSetDecisionHighPriority(const char* name, int highPriority)
    {
        Say("[table] SetDecisionHighPriority(%s, %d) -> 1\n", name != nullptr ? name : "?",
            highPriority);
        return 1;
    }

    // The condition tooltip call is recorded so a fixture can check the C# AllowTooltip property
    // reached the host table with its decision and key; no engine class is built here.
    struct ConditionTooltipRecord
    {
        std::string name;
        std::string textKey;
    };
    std::vector<ConditionTooltipRecord> g_conditionTooltips;

    unsigned char __cdecl StubSetDecisionConditionTooltip(const char* name, const char* textKey)
    {
        ConditionTooltipRecord record;
        record.name = name != nullptr ? name : "?";
        record.textKey = textKey != nullptr ? textKey : "";
        g_conditionTooltips.push_back(record);
        Say("[table] SetDecisionConditionTooltip(%s, %s) -> 1\n", record.name.c_str(),
            record.textKey.c_str());
        return 1;
    }

    unsigned char __cdecl StubSetEventKind(const char* name, int kind)
    {
        Say("[table] SetEventKind(%s, %d) -> 1\n", name != nullptr ? name : "?", kind);
        return 1;
    }

    // No event object exists here, so the write is accepted and only the call is recorded.
    unsigned char __cdecl StubSetEventTime(const char* name, int timeKind, int timeDays)
    {
        Say("[table] SetEventTime(%s, %d, %d) -> 1\n", name != nullptr ? name : "?", timeKind,
            timeDays);
        EventTimeRecord record;
        record.name = name != nullptr ? name : "?";
        record.kind = timeKind;
        record.days = timeDays;
        g_eventTimes.push_back(record);
        return 1;
    }
    unsigned char __cdecl StubSetEventTriggeredOnly(const char* name, int triggeredOnly)
    {
        Say("[table] SetEventTriggeredOnly(%s, %d) -> 1\n", name != nullptr ? name : "?",
            triggeredOnly);
        return 1;
    }
    unsigned char __cdecl StubSetEventTimeModifiers(const char*, const EventTimeModifierSpec*, int)
    {
        return 0;
    }
    unsigned char __cdecl StubSetDecisionExtra(const char* name, int slotKind, float factor,
                                               void*, void*, const EventTimeModifierSpec*, int count)
    {
        Say("[reg decision extra] %s slot=%d factor=%g entries=%d\n",
            name != nullptr ? name : "?", slotKind, factor, count);
        return 1;
    }
    unsigned char __cdecl StubSetEventOptionScore(const char*, int, float, void*, void*,
                                                  const EventTimeModifierSpec*, int)
    {
        return 0;
    }

    unsigned char __cdecl StubIsValidScope(void* object, int kind)
    {
        if (object == nullptr) return 0;
        switch (kind)
        {
        case 1: return StubIsValid(object);
        case 2:
            return object == FakeTitleCounty || object == FakeTitleKingdom ||
                           object == FakeTitleEmpire
                       ? 1
                       : 0;
        case 3: return object == FakeProvinceId ? 1 : 0;
        default: return 0;
        }
    }

    void __cdecl StubLog(int level, const unsigned char* text, int length)
    {
        if (text != nullptr && length > 0)
        {
            std::string line(reinterpret_cast<const char*>(text), static_cast<size_t>(length));
            if (line.find("negative delay") != std::string::npos) g_negativeDelayLogged = true;
            if (line.find("good_modifier failed") != std::string::npos)
                g_goodModifierFailed = true;
            if (line.find("good_custom_modifier failed") != std::string::npos)
                g_goodCustomModifierFailed = true;
            if (line.find("good_custom_modifier ok") != std::string::npos)
                ++g_goodCustomModifierOk;
            if (line.find("good_dynamic_modifier failed") != std::string::npos)
                g_goodDynamicModifierFailed = true;
            if (line.find("good_dynamic_modifier ok") != std::string::npos)
                ++g_goodDynamicModifierOk;
            if (line.find("good_target_read failed") != std::string::npos)
                g_goodTargetFailed = true;
            if (line.find("round_trip ok") != std::string::npos)
                ++g_roundTripOk;
            if (line.find("good holding effects:") != std::string::npos)
                g_holdingEffectsLine = line;
            if (line.find("round_trip failed") != std::string::npos)
                ++g_roundTripFailed;
        }
        SayLog(level, text, length);
    }

    std::wstring ExeDirectory()
    {
        wchar_t path[MAX_PATH];
        DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (length == 0 || length == MAX_PATH)
        {
            Say("[test-host] fatal: GetModuleFileNameW failed (%lu)\n", GetLastError());
            std::exit(1);
        }
        std::wstring text(path, length);
        size_t slash = text.find_last_of(L"\\/");
        return slash == std::wstring::npos ? std::wstring(L".") : text.substr(0, slash);
    }

    template <typename T>
    T Export(HMODULE module, const char* name)
    {
        auto found = reinterpret_cast<T>(GetProcAddress(module, name));
        if (found == nullptr)
            Say("[test-host] fatal: hostfxr has no export %s\n", name);
        return found;
    }

    int __cdecl StubBaseRead(void* object, int entity, int member, int witness,
                             std::int64_t* outValue);

    int g_opinionModifierCount = 0;
    int g_opinionModifierFieldCount = -1;
    int g_opinionModifierOpinion = 0;
    std::vector<std::string> g_opinionModifierNames;
    std::vector<int> g_opinionModifierOpinions;

    struct EventModifierRecord {
        std::string name;
        int fieldCount = 0;
        bool hasIcon = false;
        long long icon = 0;
        bool hasMartial = false;
        long long martialBits = 0;
    };
    int g_eventModifierCount = 0;
    std::vector<EventModifierRecord> g_eventModifierRecords;

    int __cdecl StubDeclareContent(const char* kind, const char* modId, const char* name,
                                   int order, int hasOrder,
                                   const ck2net::content::DeclaredField* fields, int fieldCount)
    {
        if (kind == nullptr || modId == nullptr || name == nullptr || fieldCount < 0 ||
            (fieldCount > 0 && fields == nullptr))
            return 0;
        Say("[table] DeclareContent(kind=%s mod=%s name=%s order=%d/%d fields=%d)\n", kind,
            modId, name, order, hasOrder, fieldCount);
        if (std::strcmp(kind, "opinion_modifier") == 0) {
            g_opinionModifierFieldCount = fieldCount;
            g_opinionModifierOpinion = 0;
            for (int index = 0; index < fieldCount; ++index) {
                if (fields[index].field != nullptr &&
                    std::strcmp(fields[index].field, "opinion") == 0) {
                    g_opinionModifierOpinion = static_cast<int>(fields[index].integer);
                }
            }
            ++g_opinionModifierCount;
            g_opinionModifierNames.emplace_back(name);
            g_opinionModifierOpinions.emplace_back(g_opinionModifierOpinion);
        }
        if (std::strcmp(kind, "event_modifier") == 0) {
            EventModifierRecord record;
            record.name = name;
            record.fieldCount = fieldCount;
            for (int index = 0; index < fieldCount; ++index) {
                if (fields[index].field == nullptr) continue;
                if (std::strcmp(fields[index].field, "icon") == 0) {
                    record.hasIcon = true;
                    record.icon = fields[index].integer;
                } else if (std::strcmp(fields[index].field, "martial") == 0) {
                    record.hasMartial = true;
                    record.martialBits = fields[index].integer;
                }
            }
            ++g_eventModifierCount;
            g_eventModifierRecords.push_back(record);
        }
        return 1;
    }

    int g_buildingCount = 0;
    // The clause fixture's own definition, kept apart from the sample's 24: only its bodies are
    // invoked by the harness.
    bool g_buildingFixtureFound = false;
    // The sample's 24 definitions, so a dropped declaration is a failure and ca_library's numbers
    // are checked at the host boundary rather than only in the plugin harness.
    struct BuildingClauseBodies {
        void* potentialBody = nullptr;
        void* potentialState = nullptr;
        void* triggerBody = nullptr;
        void* triggerState = nullptr;
    };
    // Every registered building's clause bodies, by name: the sample's 24 are answered by the
    // harness, not only registered.
    std::vector<std::pair<std::string, BuildingClauseBodies>> g_buildingClauses;

    const BuildingClauseBodies* FindBuildingClause(const char* name)
    {
        if (name == nullptr) return nullptr;
        for (const auto& entry : g_buildingClauses) {
            if (entry.first == name) return &entry.second;
        }
        return nullptr;
    }
    int g_sampleBuildings = 0;
    int g_sampleOrders = 0;
    bool g_sampleOrdersDup = false;
    std::vector<int> g_sampleOrderList;
    int g_caLibraryFields = 0;
    bool g_caLibraryPotential = false;
    bool g_caLibraryTrigger = false;
    std::vector<std::pair<std::string, long long>> g_caLibraryValues;
    std::string g_caLibraryDesc;
    std::string g_buildingClauseName;
    void* g_buildingPotentialBody = nullptr;
    void* g_buildingPotentialState = nullptr;
    void* g_buildingTriggerBody = nullptr;
    void* g_buildingTriggerState = nullptr;
    int g_minorTitleCount = 0;
    std::vector<std::string> g_minorTitleNames;
    int g_minorTitleFields = -1;
    int g_minorTitleClauseRegistrations = 0;

    unsigned char __cdecl StubRegisterMinorTitle(const char* kind, const char* modId,
                                                 const char* name, int order, int hasOrder,
                                                 const ck2net::content::DeclaredField* fields,
                                                 int fieldCount, void* holdBody, void* holdState,
                                                 void* grantBody, void* grantState, void* gainBody,
                                                 void* gainState, void* loseBody, void* loseState)
    {
        if (kind == nullptr || modId == nullptr || name == nullptr || fieldCount < 0 ||
            (fieldCount > 0 && fields == nullptr))
            return 0;
        if ((holdBody == nullptr) != (holdState == nullptr) ||
            (grantBody == nullptr) != (grantState == nullptr) ||
            (gainBody == nullptr) != (gainState == nullptr) ||
            (loseBody == nullptr) != (loseState == nullptr))
            return 0;
        Say("[table] RegisterMinorTitle(kind=%s mod=%s name=%s order=%d/%d fields=%d "
            "allowed_to_hold=%s allowed_to_grant=%s gain_effect=%s lose_effect=%s)\n",
            kind, modId, name, order, hasOrder, fieldCount,
            holdBody != nullptr ? "yes" : "no", grantBody != nullptr ? "yes" : "no",
            gainBody != nullptr ? "yes" : "no", loseBody != nullptr ? "yes" : "no");
        if (holdBody != nullptr) ++g_minorTitleClauseRegistrations;
        if (grantBody != nullptr) ++g_minorTitleClauseRegistrations;
        if (gainBody != nullptr) ++g_minorTitleClauseRegistrations;
        if (loseBody != nullptr) ++g_minorTitleClauseRegistrations;
        ++g_minorTitleCount;
        g_minorTitleNames.emplace_back(name);
        g_minorTitleFields = fieldCount;
        (void)order;
        (void)hasOrder;
        (void)fields;
        return 1;
    }

    int g_jobTitleCount = 0;
    int g_definitionClauseCount = 0;
    int g_lawClauseCount = 0;
    std::vector<std::string> g_lawClauseKeys;

    unsigned char __cdecl StubRegisterJobTitle(const char* kind, const char* modId,
                                               const char* name, int order, int hasOrder,
                                               const ck2net::content::DeclaredField* fields,
                                               int fieldCount, void* allowBody, void* allowState,
                                               void* dismissBody, void* dismissState, void* gainBody,
                                               void* gainState, void* loseBody, void* loseState,
                                               void* retireBody, void* retireState, void* deathBody,
                                               void* deathState)
    {
        if (kind == nullptr || modId == nullptr || name == nullptr || fieldCount < 0 ||
            (fieldCount > 0 && fields == nullptr))
            return 0;
        if ((allowBody == nullptr) != (allowState == nullptr) ||
            (dismissBody == nullptr) != (dismissState == nullptr) ||
            (gainBody == nullptr) != (gainState == nullptr) ||
            (loseBody == nullptr) != (loseState == nullptr) ||
            (retireBody == nullptr) != (retireState == nullptr) ||
            (deathBody == nullptr) != (deathState == nullptr))
            return 0;
        Say("[table] RegisterJobTitle(kind=%s mod=%s name=%s order=%d/%d fields=%d allow=%s "
            "dismiss=%s gain=%s lose=%s retire=%s death=%s)\n",
            kind, modId, name, order, hasOrder, fieldCount, allowBody != nullptr ? "yes" : "no",
            dismissBody != nullptr ? "yes" : "no", gainBody != nullptr ? "yes" : "no",
            loseBody != nullptr ? "yes" : "no", retireBody != nullptr ? "yes" : "no",
            deathBody != nullptr ? "yes" : "no");
        ++g_jobTitleCount;
        (void)fields;
        return 1;
    }

    unsigned char __cdecl StubSetDefinitionClause(const char* kind, const char* modId,
                                                  const char* name, const char* field, int mode,
                                                  void* body, void* state)
    {
        if (kind == nullptr || modId == nullptr || name == nullptr || field == nullptr ||
            body == nullptr || state == nullptr || (mode != 0 && mode != 1))
            return 0;
        Say("[table] SetDefinitionClause(kind=%s mod=%s name=%s field=%s mode=%s)\n", kind, modId,
            name, field, mode == 0 ? "attach" : "replace");
        ++g_definitionClauseCount;
        return 1;
    }

    unsigned char __cdecl StubSetLawClause(const char* modId, const char* name, int slot,
                                           float factor, void* body, void* state,
                                           const EventTimeModifierSpec* specs, int count,
                                           int yesThreshold, int showMaybe)
    {
        if (modId == nullptr || modId[0] == '\0' || name == nullptr || name[0] == '\0' ||
            slot < 0 || slot > 6 || count < 0 || (count > 0 && specs == nullptr) ||
            (body == nullptr) != (state == nullptr) || showMaybe < -1 || showMaybe > 1)
            return 0;
        if (slot <= 2 && body == nullptr) return 0;
        if (slot <= 2 && count > 0) return 0;
        if (slot != 6 && (yesThreshold != 0 || showMaybe != -1)) return 0;
        for (int index = 0; index < count; ++index) {
            if ((specs[index].body == nullptr) != (specs[index].state == nullptr)) return 0;
        }
        const std::string key = std::string(modId) + "\n" + name + "\n" +
                                std::to_string(slot);
        for (const std::string& seen : g_lawClauseKeys) {
            if (seen == key) return 0;
        }
        g_lawClauseKeys.push_back(key);
        Say("[table] SetLawClause(mod=%s name=%s slot=%d factor=%.3f body=%s entries=%d)\n",
            modId, name, slot, factor, body != nullptr ? "yes" : "no", count);
        ++g_lawClauseCount;
        return 1;
    }

    unsigned char __cdecl StubSetSuccessionVotingBlock(const char* modId, const char* name,
                                                       int slot, int factor, int hasMaxAmount,
                                                       int maxAmount, void* body, void* state,
                                                       const EventTimeModifierSpec* specs,
                                                       int count) {
        Say("[table] SetSuccessionVotingBlock(mod=%s name=%s slot=%d factor=%d max=%d/%d body=%s entries=%d)\n",
            modId, name, slot, factor, hasMaxAmount, maxAmount, body != nullptr ? "yes" : "no",
            count);
        (void)specs;
        return modId != nullptr && name != nullptr && slot >= 0 && slot <= 2 && count >= 0 &&
               (count == 0 || specs != nullptr) && ((body == nullptr) == (state == nullptr));
    }

    unsigned char __cdecl StubSetSuccessionVotingStances(const char* modId, const char* name,
                                                         const SuccessionVotingStanceSpec* stances,
                                                         int count) {
        Say("[table] SetSuccessionVotingStances(mod=%s name=%s count=%d)\n", modId, name, count);
        return modId != nullptr && name != nullptr && count >= 0 &&
               (count == 0 || stances != nullptr);
    }

    unsigned char __cdecl StubSetContentWeightedBlock(const char* kind, const char* modId,
                                                      const char* name, const char* field,
                                                      int factor, void* body, void* state,
                                                      const EventTimeModifierSpec* specs,
                                                      int count) {
        Say("[table] SetContentWeightedBlock(kind=%s mod=%s name=%s field=%s factor=%d body=%s entries=%d)\n",
            kind != nullptr ? kind : "?", modId != nullptr ? modId : "?",
            name != nullptr ? name : "?", field != nullptr ? field : "?", factor,
            body != nullptr ? "yes" : "no", count);
        (void)specs;
        return kind != nullptr && modId != nullptr && name != nullptr && field != nullptr &&
               count >= 0 && (count == 0 || specs != nullptr) &&
               ((body == nullptr) == (state == nullptr));
    }

    unsigned char __cdecl StubSetContentWeightedBlockFloat(const char* kind, const char* modId,
                                                           const char* name, const char* field,
                                                           float factor, void* body, void* state,
                                                           const EventTimeModifierSpec* specs,
                                                           int count) {
        Say("[table] SetContentWeightedBlockFloat(kind=%s mod=%s name=%s field=%s factor=%g body=%s entries=%d)\n",
            kind != nullptr ? kind : "?", modId != nullptr ? modId : "?",
            name != nullptr ? name : "?", field != nullptr ? field : "?",
            static_cast<double>(factor), body != nullptr ? "yes" : "no", count);
        (void)specs;
        return kind != nullptr && modId != nullptr && name != nullptr && field != nullptr &&
               count >= 0 && (count == 0 || specs != nullptr) &&
               ((body == nullptr) == (state == nullptr));
    }

    unsigned char __cdecl StubRegisterScoreValue(const char* name, int mode, void* body,
                                                 void* state) {
        Say("[table] RegisterScoreValue(name=%s mode=%d body=%s state=%s)\n",
            name != nullptr ? name : "?", mode, body != nullptr ? "yes" : "no",
            state != nullptr ? "yes" : "no");
        return name != nullptr && name[0] != '\0' && mode >= 0 && mode <= 5 &&
               body != nullptr && state != nullptr;
    }

    unsigned char __cdecl StubHasScoreValue(const char* name) {
        Say("[table] HasScoreValue(name=%s)\n", name != nullptr ? name : "?");
        return name != nullptr && name[0] != '\0' ? 1 : 0;
    }

    int g_modifierProviderCount = 0;
    std::string g_lastModifierProviderId;
    unsigned char __cdecl StubRegisterModifierProvider(const char* id, void* body,
                                                       void* state) {
        Say("[table] RegisterModifierProvider(id=%s body=%s state=%s)\n",
            id != nullptr ? id : "?", body != nullptr ? "yes" : "no",
            state != nullptr ? "yes" : "no");
        ++g_modifierProviderCount;
        g_lastModifierProviderId = id != nullptr ? id : "";
        return id != nullptr && id[0] != '\0' && body != nullptr && state != nullptr;
    }

    unsigned char __cdecl StubRegisterBuilding(const char* kind, const char* modId,
                                               const char* name, int order, int hasOrder,
                                               const ck2net::content::DeclaredField* fields,
                                               int fieldCount, void* potentialBody,
                                               void* potentialState, void* triggerBody,
                                               void* triggerState)
    {
        if (kind == nullptr || modId == nullptr || name == nullptr || fieldCount < 0 ||
            (fieldCount > 0 && fields == nullptr))
            return 0;
        if ((potentialBody == nullptr) != (potentialState == nullptr) ||
            (triggerBody == nullptr) != (triggerState == nullptr))
            return 0;
        Say("[table] RegisterBuilding(kind=%s mod=%s name=%s order=%d/%d fields=%d "
            "potential=%s trigger=%s)\n",
            kind, modId, name, order, hasOrder, fieldCount,
            potentialBody != nullptr ? "yes" : "no", triggerBody != nullptr ? "yes" : "no");
        ++g_buildingCount;
        // Kept so the harness can invoke the clause bodies the way the engine would: a host that
        // registers a clause without calling it proves only that a pointer crossed. Only the
        // clause fixture's definition is addressed by name; the sample's definitions are counted.
        if (std::strncmp(name, "ca_", 3) == 0 || std::strncmp(name, "fp_", 3) == 0) {
            ++g_sampleBuildings;
            if (!hasOrder) {
                g_sampleOrdersDup = true;  // a name+ordinal kind needs the order
            } else if (std::find(g_sampleOrderList.begin(), g_sampleOrderList.end(), order) !=
                       g_sampleOrderList.end()) {
                g_sampleOrdersDup = true;
            } else {
                g_sampleOrderList.push_back(order);
                ++g_sampleOrders;
            }
        }
        if (std::strcmp(name, "ca_library") == 0) {
            g_caLibraryFields = fieldCount;
            g_caLibraryPotential = potentialBody != nullptr && potentialState != nullptr;
            g_caLibraryTrigger = triggerBody != nullptr && triggerState != nullptr;
            g_caLibraryValues.clear();
            g_caLibraryDesc.clear();
            for (int index = 0; index < fieldCount; ++index) {
                const ck2net::content::DeclaredField& field = fields[index];
                if (field.field == nullptr) continue;
                if (field.text != nullptr)
                    g_caLibraryDesc = field.text;
                else
                    g_caLibraryValues.emplace_back(field.field, field.integer);
            }
        }
        g_buildingClauses.emplace_back(
            std::string(name), BuildingClauseBodies{potentialBody, potentialState, triggerBody,
                                                   triggerState});
        if (std::strcmp(name, "from_clause_1") == 0) {
            g_buildingFixtureFound = true;
            g_buildingClauseName = name;
            g_buildingPotentialBody = potentialBody;
            g_buildingPotentialState = potentialState;
            g_buildingTriggerBody = triggerBody;
            g_buildingTriggerState = triggerState;
        }
        return 1;
    }

    // defined_text: the entry list the ABI delivers, plus the harness's transcription of the
    // engine's choice for the two cases a mod can express - a triggered entry ahead of an
    // unconditional one, and the fallback when nothing qualifies. The engine's 0x140462F60 is the
    // only chooser in the game; this records what it would walk. A callback entry keeps a marker
    // key the way the real host's evaluator detour does, and its chosen text is the callback's
    // answer.
    struct DefinedTextRecord
    {
        std::string name;
        std::vector<std::string> keys;
        std::vector<unsigned char> triggered;
        std::vector<int> weights;
        std::vector<unsigned char> callbacks;
        std::string fallback;
        bool fallbackCallback = false;
        bool random = true;
        std::string chosen;
    };
    std::vector<DefinedTextRecord> g_definedTextRecords;

    const DefinedTextRecord* FindDefinedText(const char* name)
    {
        if (name == nullptr) return nullptr;
        for (const DefinedTextRecord& record : g_definedTextRecords) {
            if (record.name == name) return &record;
        }
        return nullptr;
    }

    struct DefinedTextEntrySource
    {
        std::string key;
        void* triggerBody = nullptr;
        void* triggerState = nullptr;
        int weight = 1;
        void* textBody = nullptr;
        void* textState = nullptr;
    };

    bool InvokeDefinedTextCallback(void* body, void* state, std::string& out)
    {
        out.clear();
        if (body == nullptr) return false;
        auto callback = reinterpret_cast<const char* (__cdecl*)(void*, void*)>(body);
        const char* answer = callback(FakeCharacter, state);
        if (answer == nullptr) return false;
        out = answer;
        return true;
    }

    unsigned char RecordStubDefinedText(const std::vector<DefinedTextEntrySource>& entries,
                                        const char* name, const char* fallbackKey,
                                        void* fallbackBody, void* fallbackState,
                                        unsigned char random)
    {
        DefinedTextRecord record;
        record.name = name;
        record.fallback = fallbackKey != nullptr ? fallbackKey : "";
        record.fallbackCallback = fallbackBody != nullptr;
        record.random = random != 0;
        int callbackCount = 0;
        int callbackSerial = 0;
        std::vector<unsigned char> qualifies;
        for (const DefinedTextEntrySource& entry : entries) {
            if (entry.textBody != nullptr) {
                ++callbackSerial;
                record.keys.push_back("__ck2net_defined_text_cb_" +
                                      std::to_string(callbackSerial) + "__");
                record.callbacks.push_back(1);
                ++callbackCount;
            } else {
                record.keys.push_back(entry.key);
                record.callbacks.push_back(0);
            }
            record.triggered.push_back(entry.triggerBody != nullptr ? 1 : 0);
            record.weights.push_back(entry.weight);
            bool answer = entry.triggerBody == nullptr;
            if (!answer) {
                auto body = reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(
                    entry.triggerBody);
                answer = body(FakeCharacter, nullptr, entry.triggerState) != 0;
            }
            qualifies.push_back(answer ? 1 : 0);
        }
        // The harness's transcription of 0x140462F60#L76-L135. random = false is the engine's
        // use_first_valid = yes: the first qualifying entry answers. random = true weights every
        // qualifying entry and draws one; this harness has no LCG, so it takes the highest weight,
        // which is how a case whose first qualifying entry is not the heaviest shows the choice.
        const int entryCount = static_cast<int>(entries.size());
        int picked = -1;
        if (!record.random) {
            for (int index = 0; index < entryCount; ++index) {
                if (qualifies[static_cast<std::size_t>(index)] != 0) {
                    picked = index;
                    break;
                }
            }
        } else {
            int bestWeight = 0;
            for (int index = 0; index < entryCount; ++index) {
                if (qualifies[static_cast<std::size_t>(index)] == 0) continue;
                if (picked < 0 || record.weights[static_cast<std::size_t>(index)] > bestWeight) {
                    picked = index;
                    bestWeight = record.weights[static_cast<std::size_t>(index)];
                }
            }
        }
        bool answered = false;
        if (picked >= 0) {
            const DefinedTextEntrySource& entry = entries[static_cast<std::size_t>(picked)];
            if (entry.textBody != nullptr)
                answered = InvokeDefinedTextCallback(entry.textBody, entry.textState, record.chosen);
            else {
                record.chosen = entry.key;
                answered = true;
            }
        }
        if (!answered) {
            if (record.fallbackCallback) {
                answered = InvokeDefinedTextCallback(fallbackBody, fallbackState, record.chosen);
                if (!answered) record.chosen.clear();
            } else if (!record.fallback.empty()) {
                record.chosen = record.fallback;
            }
        }
        const char* fallbackLabel = record.fallbackCallback
            ? "callback"
            : (record.fallback.empty() ? "none" : record.fallback.c_str());
        Say("[table] RegisterDefinedText(name=%s entries=%d callbacks=%d fallback=%s random=%d "
            "chosen=%s)\n",
            name, entryCount, callbackCount, fallbackLabel, record.random ? 1 : 0,
            record.chosen.empty() ? "none" : record.chosen.c_str());
        g_definedTextRecords.push_back(std::move(record));
        return 1;
    }

    unsigned char __cdecl StubRegisterDefinedText(const char* kind, const char* modId,
                                                  const char* name,
                                                  const DefinedTextEntrySpec* entries,
                                                  int entryCount, const char* fallbackKey,
                                                  unsigned char random)
    {
        if (kind == nullptr || modId == nullptr || name == nullptr || entryCount < 0 ||
            (entryCount > 0 && entries == nullptr))
            return 0;
        std::vector<DefinedTextEntrySource> sources;
        sources.reserve(static_cast<std::size_t>(entryCount));
        for (int index = 0; index < entryCount; ++index) {
            if (entries[index].localisationKey == nullptr ||
                entries[index].localisationKey[0] == '\0')
                return 0;
            if ((entries[index].triggerBody == nullptr) != (entries[index].triggerState == nullptr))
                return 0;
            DefinedTextEntrySource source;
            source.key = entries[index].localisationKey;
            source.triggerBody = entries[index].triggerBody;
            source.triggerState = entries[index].triggerState;
            source.weight = entries[index].weight;
            sources.push_back(std::move(source));
        }
        return RecordStubDefinedText(sources, name, fallbackKey, nullptr, nullptr, random);
    }

    unsigned char __cdecl StubRegisterDefinedTextV2(
        const char* kind, const char* modId, const char* name,
        const DefinedTextEntrySpecV2* entries, int entryCount, const char* fallbackText,
        void* fallbackBody, void* fallbackState, unsigned char random)
    {
        if (kind == nullptr || modId == nullptr || name == nullptr || entryCount < 0 ||
            (entryCount > 0 && entries == nullptr))
            return 0;
        if ((fallbackBody == nullptr) != (fallbackState == nullptr)) return 0;
        const bool fallbackHasText = fallbackText != nullptr && fallbackText[0] != '\0';
        if (fallbackBody != nullptr && fallbackHasText) return 0;
        std::vector<DefinedTextEntrySource> sources;
        sources.reserve(static_cast<std::size_t>(entryCount));
        for (int index = 0; index < entryCount; ++index) {
            const DefinedTextEntrySpecV2& entry = entries[index];
            const bool hasText = entry.text != nullptr && entry.text[0] != '\0';
            const bool hasBody = entry.textBody != nullptr;
            const bool hasState = entry.textState != nullptr;
            if (hasBody != hasState) return 0;
            if (hasBody && hasText) return 0;
            if (!hasBody && !hasText) return 0;
            if ((entry.triggerBody == nullptr) != (entry.triggerState == nullptr)) return 0;
            if (entry.reserved != 0) return 0;
            DefinedTextEntrySource source;
            if (hasBody) {
                source.textBody = entry.textBody;
                source.textState = entry.textState;
            } else {
                source.key = entry.text;
            }
            source.triggerBody = entry.triggerBody;
            source.triggerState = entry.triggerState;
            source.weight = entry.weight;
            sources.push_back(std::move(source));
        }
        return RecordStubDefinedText(sources, name, fallbackText, fallbackBody, fallbackState,
                                     random);
    }

    // The generated fill points every table word at its Stub<Name>. These bridge the entries
    // the test-host never calls directly, so no word of the bound table is null.
    unsigned char __cdecl StubAddOpinion(void*, void*, const char*, int, int, int) { return 0; }
    void __cdecl StubAddFriend(void*, void*) {}
    void __cdecl StubAddRival(void*, void*) {}
    void __cdecl StubAddLover(void*, void*) {}
    void __cdecl StubAddBetrothal(void*, void*) {}
    void __cdecl StubRevealPlot(void*, void*) {}
    int __cdecl StubBaseWrite(void* object, int entity, int member, int witness, std::int64_t value)
    {
        return ck2net::BaseWrite(object, entity, member, witness, value);
    }
    unsigned char __cdecl StubHasModifier(void* character, const char* name)
    {
        return Ck2NetModifier_Has(character, name);
    }
    unsigned char __cdecl StubAddModifier(void* character, const char* name, int days,
                                          unsigned char hidden)
    {
        return Ck2NetModifier_Add(character, name, days, hidden);
    }
    unsigned char __cdecl StubRemoveModifier(void* character, const char* name)
    {
        return Ck2NetModifier_Remove(character, name);
    }
    unsigned char __cdecl StubRemoveModifiers(void* character)
    {
        return Ck2NetModifier_RemoveAll(character);
    }
    unsigned char __cdecl StubModifierDaysLeft(void* character, const char* name, int* outDays)
    {
        return Ck2NetModifier_DaysLeft(character, name, outDays);
    }
    int __cdecl StubModifierReduceDays(void* character, const char* name, int days, int* outDays)
    {
        return Ck2NetModifier_ReduceDays(character, name, days, outDays);
    }
    int __cdecl StubModifierExtendDays(void* character, const char* name, int days, int* outDays)
    {
        return Ck2NetModifier_ExtendDays(character, name, days, outDays);
    }

    unsigned char __cdecl StubFlagDaysLeft(void*, const char* name, int* outDays)
    {
        Say("[table] FlagDaysLeft(%s)\n", name != nullptr ? name : "");
        if (outDays != nullptr) *outDays = 3;
        return 1;
    }

    void __cdecl StubSetTimedFlag(void*, const char* name, int days)
    {
        Say("[table] SetTimedFlag(%s, %d)\n", name != nullptr ? name : "", days);
    }

    int __cdecl StubReduceFlagDays(void*, const char* name, int days, int* outDays)
    {
        Say("[table] ReduceFlagDays(%s, %d)\n", name != nullptr ? name : "", days);
        if (outDays != nullptr) *outDays = 1;
        return 1;
    }

    int __cdecl StubExtendFlagDays(void*, const char* name, int days, int* outDays)
    {
        Say("[table] ExtendFlagDays(%s, %d)\n", name != nullptr ? name : "", days);
        if (outDays != nullptr) *outDays = 2;
        return 1;
    }

    unsigned char __cdecl StubHasArtifact(void*, const char* name)
    {
        Say("[table] HasArtifact(%s)\n", name != nullptr ? name : "");
        return name != nullptr && std::strcmp(name, "crown") == 0 ? 1 : 0;
    }

    unsigned char __cdecl StubAddArtifact(void*, const char* name)
    {
        Say("[table] AddArtifact(%s)\n", name != nullptr ? name : "");
        return 1;
    }

    unsigned char __cdecl StubDestroyArtifact(void*, const char* name)
    {
        Say("[table] DestroyArtifact(%s)\n", name != nullptr ? name : "");
        return 1;
    }

    int __cdecl StubArtifactSet(void*, int index, int* outId, char* outName, int nameCapacity,
                                unsigned char* outActive, unsigned char* outEquipped)
    {
        Say("[table] ArtifactSet(%d)\n", index);
        if (outId != nullptr) *outId = index == 0 ? 101 : -1;
        if (outName != nullptr && nameCapacity > 0)
            std::snprintf(outName, static_cast<std::size_t>(nameCapacity), "%s",
                          index == 0 ? "iron_crown" : "");
        if (outActive != nullptr) *outActive = index == 0 ? 1 : 0;
        if (outEquipped != nullptr) *outEquipped = index == 0 ? 1 : 0;
        return 1;
    }

    unsigned char __cdecl StubInvalidateModifiers(void* character)
    {
        return Ck2NetModifier_Invalidate(character);
    }

    // The test host stands in for the native game-thread queue: a bare token queue the pump
    // thread drains by calling the managed executor thunk the host registered.
    using TestHostGameWorkFn = void(__cdecl*)(void* item);
    std::mutex g_testGameWorkMutex;
    std::condition_variable g_testGameWorkCv;
    std::deque<void*> g_testGameWorkQueue;
    TestHostGameWorkFn g_testGameWorkExecutor = nullptr;
    int g_testGameWorkDrained = 0;
    // Bumped by a queue push or a state wake so the pump thread can condition-wait instead of
    // spinning, and so the harness can wait for a pump pass after changing stand-in state.
    unsigned long long g_testGameWorkEvents = 0;
    unsigned long long g_testGameWorkPasses = 0;
    // Checked by the harness pump loop: when set, the pump thread stops draining game-thread
    // jobs, so the deferral of the quit commit until after the 200 and the screenshot poll
    // stall can hold the pump from inside a job.
    std::atomic<bool> g_testHostPumpHold{false};

    void TestHostWakePump()
    {
        {
            std::lock_guard<std::mutex> lock(g_testGameWorkMutex);
            ++g_testGameWorkEvents;
        }
        g_testGameWorkCv.notify_all();
    }

    void __cdecl StubSetGameThreadExecutor(void* executor)
    {
        std::lock_guard<std::mutex> lock(g_testGameWorkMutex);
        g_testGameWorkExecutor = reinterpret_cast<TestHostGameWorkFn>(executor);
    }

    int __cdecl StubQueueGameThreadWork(void* item)
    {
        {
            std::lock_guard<std::mutex> lock(g_testGameWorkMutex);
            if (g_testGameWorkQueue.size() >= 256) return 0;
            g_testGameWorkQueue.push_back(item);
            ++g_testGameWorkEvents;
        }
        g_testGameWorkCv.notify_all();
        return 1;
    }

    int TestHostDrainGameWork()
    {
        int drained = 0;
        for (;;)
        {
            TestHostGameWorkFn executor = nullptr;
            void* item = nullptr;
            {
                std::lock_guard<std::mutex> lock(g_testGameWorkMutex);
                if (g_testHostPumpHold.load() || g_testGameWorkQueue.empty()) break;
                executor = g_testGameWorkExecutor;
                if (executor == nullptr) break;
                item = g_testGameWorkQueue.front();
                g_testGameWorkQueue.pop_front();
            }
            executor(item);
            ++g_testGameWorkDrained;
            ++drained;
        }
        return drained;
    }

    // Stand-in for ABI word 161 ReadGameStatus: the HTTP harness sets the phase/session values
    // directly, so the managed route's JSON shape is proved without an engine.
    struct TestHostGameStatus
    {
        int phase = 0;
        int pausedKnown = 0;
        int paused = 0;
        int speedKnown = 0;
        int speed = 1;
        int dateKnown = 0;
        int date = 0;
        int playerKnown = 0;
        int playerId = 0;
        char name[128] = {};
        int pausedByEvent = -1;
    };
    TestHostGameStatus g_testHostGameStatus{};

    void SetTestHostGameStatus(int phase, int pausedKnown, int paused, int speedKnown, int speed,
                               int dateKnown, int date, int playerKnown, int playerId,
                               const char* playerName, int pausedByEvent = -1)
    {
        g_testHostGameStatus.phase = phase;
        g_testHostGameStatus.pausedKnown = pausedKnown;
        g_testHostGameStatus.paused = paused;
        g_testHostGameStatus.speedKnown = speedKnown;
        g_testHostGameStatus.speed = speed;
        g_testHostGameStatus.dateKnown = dateKnown;
        g_testHostGameStatus.date = date;
        g_testHostGameStatus.playerKnown = playerKnown;
        g_testHostGameStatus.playerId = playerId;
        std::snprintf(g_testHostGameStatus.name, sizeof(g_testHostGameStatus.name), "%s",
                      playerName != nullptr ? playerName : "");
        g_testHostGameStatus.pausedByEvent = pausedByEvent;
    }

    // The simulated frontend tick after an armed launch: the route polls status; after
    // g_testHostLaunchTicks polls the stand-in moves the phase to inGame and fills the loaded
    // save's session fields, like the real 0x140710A00 -> idler creation does on a later tick.
    int g_testHostLoadLastPlayerType = -1;
    int g_testHostLoadLastPlayerId = -1;
    bool g_testHostLaunchArmed = false;
    int g_testHostLaunchTicks = 0;
    // A slow loading-screen tick: the armed launch reaches inGame only after this delay.
    unsigned long long g_testHostLaunchDelayMs = 0;
    unsigned long long g_testHostLaunchArmedAt = 0;
    // POST /game/return-to-menu's simulated idler tick: the route's status polls move the phase
    // to mainMenu after g_testHostReturnTicks reads.
    bool g_testHostReturnPending = false;
    int g_testHostReturnTicks = 0;

    unsigned char __cdecl StubReadGameStatus(int* values, char* nameUtf8, int nameCapacity)
    {
        if (values == nullptr) return 0;
        // The simulated idler tick after POST /game/return-to-menu: after g_testHostReturnTicks
        // status reads the session is gone and the game is back on the main menu.
        if (g_testHostReturnPending)
        {
            if (g_testHostReturnTicks > 0)
            {
                --g_testHostReturnTicks;
            }
            else
            {
                g_testHostReturnPending = false;
                g_testHostGameStatus.phase = 2;
                g_testHostGameStatus.pausedKnown = 0;
                g_testHostGameStatus.paused = 0;
                g_testHostGameStatus.speedKnown = 0;
                g_testHostGameStatus.speed = 0;
                g_testHostGameStatus.dateKnown = 0;
                g_testHostGameStatus.date = 0;
                g_testHostGameStatus.playerKnown = 0;
                g_testHostGameStatus.playerId = 0;
                g_testHostGameStatus.name[0] = '\0';
                g_testHostGameStatus.pausedByEvent = -1;
            }
        }
        if (g_testHostLaunchArmed &&
            (g_testHostLaunchDelayMs == 0 ||
             GetTickCount64() - g_testHostLaunchArmedAt >= g_testHostLaunchDelayMs))
        {
            if (g_testHostLaunchTicks > 0)
            {
                --g_testHostLaunchTicks;
            }
            else
            {
                g_testHostLaunchArmed = false;
                g_testHostGameStatus.phase = 3;
                g_testHostGameStatus.pausedKnown = 1;
                g_testHostGameStatus.paused = 0;
                g_testHostGameStatus.speedKnown = 1;
                g_testHostGameStatus.speed = 2;
                g_testHostGameStatus.dateKnown = 1;
                g_testHostGameStatus.date = 9720311;
                const int launchPlayerId =
                    g_testHostLoadLastPlayerId > 0 ? g_testHostLoadLastPlayerId : 7;
                g_testHostGameStatus.playerKnown = 1;
                g_testHostGameStatus.playerId = launchPlayerId;
                std::snprintf(g_testHostGameStatus.name, sizeof(g_testHostGameStatus.name), "%s",
                              launchPlayerId == 7 ? "Bjorn" : "Player");
                g_testHostGameStatus.pausedByEvent = -1;
            }
        }
        values[0] = g_testHostGameStatus.phase;
        values[1] = g_testHostGameStatus.pausedKnown;
        // Native slot 2 is the effective paused state: manual pause byte OR event-wait stop.
        values[2] = (g_testHostGameStatus.paused != 0 || g_testHostGameStatus.pausedByEvent == 1) ? 1 : 0;
        values[3] = g_testHostGameStatus.speedKnown;
        values[4] = g_testHostGameStatus.speed;
        values[5] = g_testHostGameStatus.dateKnown;
        values[6] = g_testHostGameStatus.date;
        values[7] = g_testHostGameStatus.playerKnown;
        values[8] = g_testHostGameStatus.playerId;
        values[9] = g_testHostGameStatus.pausedByEvent;
        if (nameUtf8 != nullptr && nameCapacity > 0)
        {
            std::snprintf(nameUtf8, static_cast<std::size_t>(nameCapacity), "%s",
                          g_testHostGameStatus.name);
        }
        return 1;
    }

    // Stand-in for ABI word 163 GameTimeWrite: the HTTP harness keeps the paused byte, speed
    // and armed pauseOn in g_testHostGameStatus/g_testHostPauseOn, validates like the native
    // function and records the pump thread it ran on.
    int g_testHostPauseOn = 0;
    int g_gameTimeRouteCalls = 0;
    DWORD g_gameTimeRouteLastThreadId = 0;

    unsigned char __cdecl StubGameTimeWrite(const int* request, int* reply)
    {
        ++g_gameTimeRouteCalls;
        g_gameTimeRouteLastThreadId = GetCurrentThreadId();
        if (reply != nullptr)
        {
            reply[0] = 0;
            reply[1] = 0;
            reply[2] = 0;
        }
        if (request == nullptr || reply == nullptr) return 4;
        const int flags = request[0];
        if (flags == 0 || (flags & ~7) != 0) return 4;
        const bool setPause = (flags & 1) != 0;
        const bool setSpeed = (flags & 2) != 0;
        const bool setPauseOn = (flags & 4) != 0;
        if (setPause && request[1] != 0 && request[1] != 1) return 4;
        if (setSpeed && (request[2] < 1 || request[2] > 5)) return 4;
        if (setPauseOn && request[3] < 0) return 4;
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (setPause)
        {
            g_testHostGameStatus.pausedKnown = 1;
            g_testHostGameStatus.paused = request[1] != 0 ? 1 : 0;
        }
        if (setSpeed)
        {
            g_testHostGameStatus.speedKnown = 1;
            g_testHostGameStatus.speed = request[2];
        }
        if (setPauseOn) g_testHostPauseOn = request[3];
        reply[0] = g_testHostGameStatus.paused != 0 ? 1 : 0;
        reply[1] = g_testHostGameStatus.speed;
        reply[2] = g_testHostPauseOn;
        return 0;
    }

    // Stand-ins for ABI words 164 GetSaveDirectory, 165 LoadSave and 167 ReadActiveSaveDirectory
    // (POST /game/load): the harness points the captured and active save folders at temp
    // directories it fills (the active one simulates a mod user_dir mount), and the load stand-in
    // records the path, phase and thread and simulates the loaded game's session fields on success.
    std::string g_testHostSaveDirectory;
    std::string g_testHostActiveSaveDirectory;
    // The active user directory the co-save save-event stand-in joins with the relative path
    // (the parent of save games, with a mod user_dir folder when the harness simulates one).
    std::string g_testHostActiveUserDirectory;

    // Stand-in for ABI word 210 SetSaveEventObserver: stores the managed observer thunk and
    // fires hand-built 40-byte CoSaveEvent records at it like the native bridge does.
    struct TestHostCoSaveEvent
    {
        int event;
        int flags;
        int result;
        int ironman;
        const char* streamPath;
        const char* saveName;
        const char* absolutePath;
    };
    static_assert(sizeof(TestHostCoSaveEvent) == 40, "the CoSaveEvent mirror is 40 bytes on x64");
    using TestHostCoSaveObserverFn = void(__cdecl*)(const TestHostCoSaveEvent* event);
    TestHostCoSaveObserverFn g_testHostSaveObserver = nullptr;
    int g_testHostSaveEventCalls = 0;

    void __cdecl StubSetSaveEventObserver(void* observer)
    {
        g_testHostSaveObserver = reinterpret_cast<TestHostCoSaveObserverFn>(observer);
    }

    bool EmitTestSaveEvent(int event, const char* streamPath, int flags, int result, int ironman)
    {
        if (g_testHostSaveObserver == nullptr) return false;
        ++g_testHostSaveEventCalls;
        TestHostCoSaveEvent record{};
        record.event = event;
        record.flags = flags;
        record.result = result;
        record.ironman = ironman;
        std::string saveName;
        std::string absolutePath;
        if (streamPath != nullptr && streamPath[0] != '\0')
        {
            record.streamPath = streamPath;
            const char* leaf = streamPath;
            for (const char* at = streamPath; *at != '\0'; ++at)
            {
                if (*at == '/' || *at == '\\') leaf = at + 1;
            }
            saveName = leaf;
            record.saveName = saveName.c_str();
            if (!g_testHostActiveUserDirectory.empty())
            {
                absolutePath = g_testHostActiveUserDirectory;
                while (!absolutePath.empty() &&
                       (absolutePath.back() == '\\' || absolutePath.back() == '/'))
                    absolutePath.pop_back();
                absolutePath += '\\';
                for (const char* at = streamPath; *at != '\0'; ++at)
                    absolutePath += *at == '/' ? '\\' : *at;
                record.absolutePath = absolutePath.c_str();
            }
        }
        g_testHostSaveObserver(&record);
        return true;
    }

    int g_testHostReadSaveDirectoryCalls = 0;
    DWORD g_testHostReadSaveDirectoryLastThreadId = 0;
    int g_testHostLoadStatus = -1;  // -1 derives from the phase; otherwise the status byte returned
    int g_testHostLoadCalls = 0;
    int g_testHostLoadLastPhase = 0;
    DWORD g_testHostLoadLastThreadId = 0;
    std::string g_testHostLoadLastPath;
    // The drained-token count when load / arm ran: equal values prove both calls were made in
    // one pump job (one drained token), not two adjacent jobs.
    int g_testHostLoadDrain = -1;
    int g_testHostArmDrain = -1;

    int __cdecl StubGetSaveDirectory(char* buffer, int capacity)
    {
        if (buffer == nullptr || capacity <= 0) return 0;
        buffer[0] = '\0';
        const int length = static_cast<int>(g_testHostSaveDirectory.size());
        if (length <= 0 || length >= capacity) return 0;
        std::memcpy(buffer, g_testHostSaveDirectory.data(), static_cast<size_t>(length));
        buffer[length] = '\0';
        return length;
    }

    int __cdecl StubReadActiveSaveDirectory(char* buffer, int capacity)
    {
        ++g_testHostReadSaveDirectoryCalls;
        g_testHostReadSaveDirectoryLastThreadId = GetCurrentThreadId();
        if (buffer == nullptr || capacity <= 0) return 0;
        buffer[0] = '\0';
        const int length = static_cast<int>(g_testHostActiveSaveDirectory.size());
        if (length <= 0 || length >= capacity) return 0;
        std::memcpy(buffer, g_testHostActiveSaveDirectory.data(), static_cast<size_t>(length));
        buffer[length] = '\0';
        return length;
    }

    unsigned char __cdecl StubLoadSave(const char* relativePathUtf8, int* outPhase)
    {
        ++g_testHostLoadCalls;
        g_testHostLoadLastThreadId = GetCurrentThreadId();
        g_testHostLoadDrain = g_testGameWorkDrained;
        g_testHostLoadLastPath = relativePathUtf8 != nullptr ? relativePathUtf8 : "";
        g_testHostLoadLastPhase = g_testHostGameStatus.phase;
        if (outPhase != nullptr) *outPhase = 0;
        if (g_testHostLoadStatus >= 0)
            return static_cast<unsigned char>(g_testHostLoadStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase != 2 && g_testHostGameStatus.phase != 3) return 2;
        // Native refuses an inGame load fail-closed before any engine call (status 7): the
        // engine has no in-game load and the live session is kept untouched.
        if (g_testHostGameStatus.phase == 3) return 7;
        g_testHostLaunchArmed = false;
        if (outPhase != nullptr) *outPhase = 2;
        return 0;
    }

    // Stand-in for ABI word 172 LoadSaveWithPlayer (POST /game/load): the same load simulation
    // as word 165, plus the saved player type/id the route parsed from the save header; the
    // mainMenu load reports that player id once the simulated frontend tick reaches inGame.
    unsigned char __cdecl StubLoadSaveWithPlayer(const char* relativePathUtf8, int playerType,
                                                 int playerId, int* outPhase)
    {
        g_testHostLoadLastPlayerType = playerType;
        g_testHostLoadLastPlayerId = playerId;
        return StubLoadSave(relativePathUtf8, outPhase);
    }

    // Stand-in for ABI word 171 ArmFrontendLaunch (POST /game/load from mainMenu): derives the
    // status from the harness phase and arms the simulated frontend tick, which the next status
    // reads complete; records the pump thread it ran on.
    int g_testHostArmStatus = -1;  // -1 derives from the phase; otherwise the status byte returned
    int g_testHostArmCalls = 0;
    int g_testHostArmLastPhase = 0;
    DWORD g_testHostArmLastThreadId = 0;

    unsigned char __cdecl StubArmFrontendLaunch()
    {
        ++g_testHostArmCalls;
        g_testHostArmLastThreadId = GetCurrentThreadId();
        g_testHostArmDrain = g_testGameWorkDrained;
        g_testHostArmLastPhase = g_testHostGameStatus.phase;
        if (g_testHostArmStatus >= 0)
        {
            if (g_testHostArmStatus == 1 && g_testHostGameStatus.phase == 2)
            {
                g_testHostLaunchArmed = true;
                g_testHostLaunchTicks = 1;
                g_testHostLaunchArmedAt = GetTickCount64();
            }
            return static_cast<unsigned char>(g_testHostArmStatus);
        }
        if (g_testHostGameStatus.phase == 3) return 1;
        if (g_testHostGameStatus.phase != 2) return 2;
        g_testHostLaunchArmed = true;
        g_testHostLaunchTicks = 1;
        g_testHostLaunchArmedAt = GetTickCount64();
        return 0;
    }

    // Stand-ins for ABI words 169 ReadActiveEvents, 170 SelectActiveEventOption and
    // 186 ReadActiveEventsWithTooltips (GET /game/events/active, POST /game/events/choice).
    // The harness owns a list of displayed event snapshots in the same flat-buffer wire shape
    // the native plugin writes; a consumed event disappears from the list and its id answers
    // stale.
    struct TestHostActiveEventOption
    {
        int rawIndex = 0;
        std::string text;
        bool hasTooltip = false;
        std::string tooltip;
    };

    struct TestHostActiveEvent
    {
        std::string id;
        bool hasEventName = false;
        std::string eventName;
        int eventId = -1;
        int kind = -1;
        int windowVariant = 0;
        bool hasCharacter = false;
        int characterId = -1;
        std::string characterName;
        bool hasProvince = false;
        int provinceId = -1;
        std::string title;
        std::string description;
        std::vector<TestHostActiveEventOption> options;
        bool present = true;
    };

    std::vector<TestHostActiveEvent> g_testHostActiveEvents;
    // Events revealed when a choice is accepted (the engine's chained/next event window).
    std::vector<TestHostActiveEvent> g_testHostActiveChainedEvents;
    int g_testHostReadActiveStatus = -1;
    int g_testHostSelectActiveStatus = -1;
    int g_testHostReadActiveCalls = 0;
    int g_testHostReadActiveWithTooltipsCalls = 0;
    // Emulates rendered option tooltip text changing between reads: the encoder adds
    // padBytes + encodeCalls * padGrowth bytes to the reported and required size.
    int g_testHostReadActivePadBytes = 0;
    int g_testHostReadActivePadGrowth = 0;
    int g_testHostReadActiveEncodeCalls = 0;
    int g_testHostSelectActiveCalls = 0;
    DWORD g_testHostReadActiveLastThreadId = 0;
    DWORD g_testHostSelectActiveLastThreadId = 0;
    // false: the word answers ok but every tooltip is omitted (the plugin's unresolved-builder
    // fail-closed shape).
    bool g_testHostReadActiveTooltipsAvailable = true;
    std::string g_testHostSelectLastToken;
    int g_testHostSelectLastOption = -1;
    int g_testHostSelectLastRawIndex = -1;

    void ClearTestHostActiveEvents()
    {
        g_testHostActiveEvents.clear();
        g_testHostActiveChainedEvents.clear();
        g_testHostReadActiveStatus = -1;
        g_testHostSelectActiveStatus = -1;
        g_testHostReadActiveCalls = 0;
        g_testHostReadActiveWithTooltipsCalls = 0;
        g_testHostReadActivePadBytes = 0;
        g_testHostReadActivePadGrowth = 0;
        g_testHostReadActiveEncodeCalls = 0;
        g_testHostSelectActiveCalls = 0;
        g_testHostReadActiveTooltipsAvailable = true;
        g_testHostSelectLastToken.clear();
        g_testHostSelectLastOption = -1;
        g_testHostSelectLastRawIndex = -1;
    }

    void AddTestHostActiveEvent(const TestHostActiveEvent& event)
    {
        g_testHostActiveEvents.push_back(event);
    }

    unsigned char __cdecl EncodeTestHostReadActiveEvents(void* outBuffer, int outCapacity,
                                                         int* outWrittenBytes, int* outEventCount,
                                                         bool includeTooltips)
    {
        g_testHostReadActiveLastThreadId = GetCurrentThreadId();
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (outEventCount != nullptr) *outEventCount = 0;
        if (g_testHostReadActiveStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadActiveStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        std::vector<const TestHostActiveEvent*> live;
        for (const TestHostActiveEvent& event : g_testHostActiveEvents)
        {
            if (event.present) live.push_back(&event);
        }
        auto stringBytes = [](const std::string& text) { return static_cast<int>(text.size()) + 1; };
        int required = 16 + static_cast<int>(live.size()) * 112;
        for (const TestHostActiveEvent* event : live)
        {
            required += stringBytes(event->id) + stringBytes(event->title) +
                        stringBytes(event->description);
            if (event->hasEventName) required += stringBytes(event->eventName);
            if (event->hasCharacter) required += stringBytes(event->characterName);
            for (const TestHostActiveEventOption& option : event->options)
            {
                required += stringBytes(option.text);
                if (includeTooltips && g_testHostReadActiveTooltipsAvailable && option.hasTooltip)
                    required += stringBytes(option.tooltip);
            }
        }
        required += g_testHostReadActivePadBytes +
                    g_testHostReadActiveEncodeCalls * g_testHostReadActivePadGrowth;
        ++g_testHostReadActiveEncodeCalls;
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outEventCount != nullptr) *outEventCount = static_cast<int>(live.size());
        if (outBuffer == nullptr || outCapacity < required) return 4;
        unsigned char* buffer = static_cast<unsigned char*>(outBuffer);
        std::memset(buffer, 0, static_cast<size_t>(required));
        auto putInt = [&](int offset, int value) {
            std::memcpy(buffer + offset, &value, sizeof(value));
        };
        putInt(0, includeTooltips ? 2 : 1);
        putInt(4, 112);
        putInt(8, static_cast<int>(live.size()));
        int offset = 16 + static_cast<int>(live.size()) * 112;
        auto appendString = [&](const std::string& text) {
            const int at = offset;
            std::memcpy(buffer + at, text.c_str(), text.size() + 1);
            offset += static_cast<int>(text.size()) + 1;
            return at;
        };
        for (size_t index = 0; index < live.size(); ++index)
        {
            const TestHostActiveEvent& event = *live[index];
            const int record = 16 + static_cast<int>(index) * 112;
            putInt(record + 0, appendString(event.id));
            putInt(record + 4, event.hasEventName ? appendString(event.eventName) : -1);
            putInt(record + 8, event.eventId > 0 ? event.eventId : -1);
            putInt(record + 12, event.kind >= 0 && event.kind <= 7 ? event.kind : -1);
            putInt(record + 16, event.windowVariant);
            putInt(record + 20, event.hasCharacter ? event.characterId : -1);
            putInt(record + 24, event.hasCharacter ? appendString(event.characterName) : -1);
            putInt(record + 28, event.hasProvince ? event.provinceId : -1);
            putInt(record + 32, appendString(event.title));
            putInt(record + 36, appendString(event.description));
            int optionCount = static_cast<int>(event.options.size());
            if (optionCount > 4) optionCount = 4;
            putInt(record + 40, optionCount);
            for (int optionIndex = 0; optionIndex < optionCount; ++optionIndex)
            {
                const int optionRecord = record + 48 + optionIndex * 16;
                const TestHostActiveEventOption& option =
                    event.options[static_cast<size_t>(optionIndex)];
                putInt(optionRecord + 0, optionIndex);
                putInt(optionRecord + 4, option.rawIndex);
                putInt(optionRecord + 8, appendString(option.text));
                int tooltipOffset = 0;
                if (includeTooltips)
                {
                    tooltipOffset = g_testHostReadActiveTooltipsAvailable && option.hasTooltip
                                        ? appendString(option.tooltip)
                                        : -1;
                }
                putInt(optionRecord + 12, tooltipOffset);
            }
        }
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        return 0;
    }

    unsigned char __cdecl StubReadActiveEvents(void* outBuffer, int outCapacity, int* outWrittenBytes,
                                               int* outEventCount)
    {
        ++g_testHostReadActiveCalls;
        return EncodeTestHostReadActiveEvents(outBuffer, outCapacity, outWrittenBytes,
                                              outEventCount, false);
    }

    unsigned char __cdecl StubReadActiveEventsWithTooltips(void* outBuffer, int outCapacity,
                                                           int* outWrittenBytes,
                                                           int* outEventCount)
    {
        ++g_testHostReadActiveWithTooltipsCalls;
        return EncodeTestHostReadActiveEvents(outBuffer, outCapacity, outWrittenBytes,
                                              outEventCount, true);
    }

    unsigned char __cdecl StubSelectActiveEventOption(const char* tokenUtf8, int displayOptionIndex)
    {
        ++g_testHostSelectActiveCalls;
        g_testHostSelectActiveLastThreadId = GetCurrentThreadId();
        g_testHostSelectLastToken = tokenUtf8 != nullptr ? tokenUtf8 : "";
        g_testHostSelectLastOption = displayOptionIndex;
        g_testHostSelectLastRawIndex = -1;
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (g_testHostSelectActiveStatus >= 0)
            return static_cast<unsigned char>(g_testHostSelectActiveStatus);
        if (tokenUtf8 == nullptr || tokenUtf8[0] == '\0')
        {
            SayLog(1, reinterpret_cast<const unsigned char*>(
                           "active event choice: empty event id - 404"),
                   static_cast<int>(std::strlen("active event choice: empty event id - 404")));
            return 4;
        }
        for (TestHostActiveEvent& event : g_testHostActiveEvents)
        {
            if (!event.present || event.id != tokenUtf8) continue;
            if (displayOptionIndex < 0 ||
                displayOptionIndex >= static_cast<int>(event.options.size()))
            {
                return 5;
            }
            g_testHostSelectLastRawIndex =
                event.options[static_cast<size_t>(displayOptionIndex)].rawIndex;
            event.present = false;
            for (const TestHostActiveEvent& chained : g_testHostActiveChainedEvents)
            {
                g_testHostActiveEvents.push_back(chained);
            }
            g_testHostActiveChainedEvents.clear();
            return 0;
        }
        const std::string line =
            std::string("active event choice: unknown or stale event id '") + tokenUtf8 + "' - 404";
        SayLog(1, reinterpret_cast<const unsigned char*>(line.data()),
               static_cast<int>(line.size()));
        return 4;
    }

    // Stand-ins for ABI words 173 ReadDecisions and 174 TakeDecision (GET /game/decisions,
    // POST /game/decisions/{name}). The harness owns decision snapshots in the flat-buffer wire
    // shape the native plugin writes; a take records its arguments and answers the configured
    // status or 0 with the active player's id and the target id.
    struct TestHostDecision
    {
        std::string name;
        std::string kind = "personal";
        int potential = 1;
        int allow = 1;
        int targetCount = -1;
        std::vector<int> targets;
        bool targeted = false;
        bool hasTooltips = false;
        std::string descriptionTooltip;
        std::string effectsTooltip;
        std::string conditionsTooltip;
        std::string highPriorityTooltip;
    };

    std::vector<TestHostDecision> g_testHostDecisions;
    // Raw wire override for malformed-reply tests: when useRaw is set, StubReadDecisions copies these
    // bytes verbatim (status 0) and reports rawWritten when >= 0, bypassing the encoder.
    std::vector<unsigned char> g_testHostReadDecisionsRaw;
    bool g_testHostReadDecisionsUseRaw = false;
    int g_testHostReadDecisionsRawWritten = -1;
    int g_testHostReadDecisionsStatus = -1;
    int g_testHostTakeDecisionStatus = -1;
    int g_testHostReadDecisionsCalls = 0;
    int g_testHostReadDecisionsWithTooltipsCalls = 0;
    // Emulates rendered tooltip text changing between reads: the encoder adds
    // padBytes + encodeCalls * padGrowth bytes to the reported and required size.
    int g_testHostReadDecisionsPadBytes = 0;
    int g_testHostReadDecisionsPadGrowth = 0;
    int g_testHostReadDecisionsEncodeCalls = 0;
    // false: word 189 answers ok with header version 2 and every tooltip offset -1 (the
    // plugin's unresolved-builder fail-closed shape).
    bool g_testHostReadDecisionsTooltipsAvailable = true;
    int g_testHostTakeDecisionCalls = 0;
    DWORD g_testHostReadDecisionsLastThreadId = 0;
    DWORD g_testHostTakeDecisionLastThreadId = 0;
    int g_testHostReadDecisionsLastCharacterId = -1;
    std::string g_testHostTakeDecisionLastName;
    int g_testHostTakeDecisionLastTarget = -1;

    void ClearTestHostDecisions()
    {
        g_testHostDecisions.clear();
        g_testHostReadDecisionsRaw.clear();
        g_testHostReadDecisionsUseRaw = false;
        g_testHostReadDecisionsRawWritten = -1;
        g_testHostReadDecisionsStatus = -1;
        g_testHostTakeDecisionStatus = -1;
        g_testHostReadDecisionsCalls = 0;
        g_testHostReadDecisionsWithTooltipsCalls = 0;
        g_testHostReadDecisionsPadBytes = 0;
        g_testHostReadDecisionsPadGrowth = 0;
        g_testHostReadDecisionsEncodeCalls = 0;
        g_testHostReadDecisionsTooltipsAvailable = true;
        g_testHostTakeDecisionCalls = 0;
        g_testHostReadDecisionsLastCharacterId = -1;
        g_testHostTakeDecisionLastName.clear();
        g_testHostTakeDecisionLastTarget = -1;
    }

    unsigned char __cdecl EncodeTestHostReadDecisions(bool includeTooltips, void* outBuffer,
                                                      int outCapacity, int* outWrittenBytes,
                                                      int* outDecisionCount, int characterId)
    {
        g_testHostReadDecisionsLastThreadId = GetCurrentThreadId();
        g_testHostReadDecisionsLastCharacterId = characterId;
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (outDecisionCount != nullptr) *outDecisionCount = 0;
        if (g_testHostReadDecisionsStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadDecisionsStatus);
        if (g_testHostReadDecisionsUseRaw)
        {
            const int rawSize = static_cast<int>(g_testHostReadDecisionsRaw.size());
            const int reported =
                g_testHostReadDecisionsRawWritten >= 0 ? g_testHostReadDecisionsRawWritten : rawSize;
            if (outWrittenBytes != nullptr) *outWrittenBytes = reported;
            if (outDecisionCount != nullptr) *outDecisionCount = 0;
            if (outBuffer == nullptr || outCapacity < rawSize) return 4;
            if (rawSize > 0)
                std::memcpy(outBuffer, g_testHostReadDecisionsRaw.data(),
                            static_cast<size_t>(rawSize));
            return 0;
        }
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        const int recordSize = includeTooltips ? 48 : 32;
        const int resolvedCharacter =
            characterId != 0 ? characterId : g_testHostGameStatus.playerId;
        const std::string characterName =
            characterId != 0 ? ("Char" + std::to_string(characterId)) : std::string(g_testHostGameStatus.name);
        auto stringBytes = [](const std::string& text) { return static_cast<int>(text.size()) + 1; };
        int required = 32 + static_cast<int>(g_testHostDecisions.size()) * recordSize;
        required += stringBytes(characterName);
        for (const TestHostDecision& decision : g_testHostDecisions)
        {
            required += stringBytes(decision.name) + stringBytes(decision.kind);
            required += static_cast<int>(decision.targets.size()) * 4;
            if (includeTooltips && g_testHostReadDecisionsTooltipsAvailable && decision.hasTooltips)
            {
                required += stringBytes(decision.descriptionTooltip) +
                            stringBytes(decision.effectsTooltip) +
                            stringBytes(decision.conditionsTooltip) +
                            stringBytes(decision.highPriorityTooltip);
            }
        }
        required += g_testHostReadDecisionsPadBytes +
                    g_testHostReadDecisionsEncodeCalls * g_testHostReadDecisionsPadGrowth;
        ++g_testHostReadDecisionsEncodeCalls;
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outDecisionCount != nullptr) *outDecisionCount = static_cast<int>(g_testHostDecisions.size());
        if (outBuffer == nullptr || outCapacity < required) return 4;
        unsigned char* buffer = static_cast<unsigned char*>(outBuffer);
        std::memset(buffer, 0, static_cast<size_t>(required));
        auto putInt = [&](int offset, int value) {
            std::memcpy(buffer + offset, &value, sizeof(value));
        };
        int offset = 32 + static_cast<int>(g_testHostDecisions.size()) * recordSize;
        auto appendString = [&](const std::string& text) {
            const int at = offset;
            std::memcpy(buffer + at, text.c_str(), text.size() + 1);
            offset += static_cast<int>(text.size()) + 1;
            return at;
        };
        const int characterNameOffset = appendString(characterName);
        for (size_t index = 0; index < g_testHostDecisions.size(); ++index)
        {
            const TestHostDecision& decision = g_testHostDecisions[index];
            const int record = 32 + static_cast<int>(index) * recordSize;
            putInt(record + 0, appendString(decision.name));
            putInt(record + 4, appendString(decision.kind));
            putInt(record + 8, decision.potential);
            putInt(record + 12, decision.allow);
            putInt(record + 16, decision.targetCount);
            if (!decision.targets.empty())
            {
                putInt(record + 20, offset);
                putInt(record + 24, static_cast<int>(decision.targets.size()));
                for (int target : decision.targets)
                {
                    std::memcpy(buffer + offset, &target, sizeof(target));
                    offset += 4;
                }
            }
            else
            {
                putInt(record + 20, -1);
                putInt(record + 24, 0);
            }
            if (includeTooltips)
            {
                putInt(record + 32, -1);
                putInt(record + 36, -1);
                putInt(record + 40, -1);
                putInt(record + 44, -1);
                if (g_testHostReadDecisionsTooltipsAvailable && decision.hasTooltips)
                {
                    putInt(record + 32, appendString(decision.descriptionTooltip));
                    putInt(record + 36, appendString(decision.effectsTooltip));
                    putInt(record + 40, appendString(decision.conditionsTooltip));
                    putInt(record + 44, appendString(decision.highPriorityTooltip));
                }
            }
        }
        putInt(0, includeTooltips ? 2 : 1);
        putInt(4, recordSize);
        putInt(8, static_cast<int>(g_testHostDecisions.size()));
        putInt(12, resolvedCharacter);
        putInt(16, characterNameOffset);
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        return 0;
    }

    unsigned char __cdecl StubReadDecisions(void* outBuffer, int outCapacity, int* outWrittenBytes,
                                            int* outDecisionCount, int characterId)
    {
        ++g_testHostReadDecisionsCalls;
        return EncodeTestHostReadDecisions(false, outBuffer, outCapacity, outWrittenBytes,
                                           outDecisionCount, characterId);
    }

    unsigned char __cdecl StubReadDecisionsWithTooltips(void* outBuffer, int outCapacity,
                                                        int* outWrittenBytes,
                                                        int* outDecisionCount, int characterId)
    {
        ++g_testHostReadDecisionsWithTooltipsCalls;
        return EncodeTestHostReadDecisions(true, outBuffer, outCapacity, outWrittenBytes,
                                           outDecisionCount, characterId);
    }

    unsigned char __cdecl StubTakeDecision(const char* nameUtf8, int targetCharacterId,
                                           int* outCharacterId, int* outTargetId)
    {
        ++g_testHostTakeDecisionCalls;
        g_testHostTakeDecisionLastThreadId = GetCurrentThreadId();
        g_testHostTakeDecisionLastName = nameUtf8 != nullptr ? nameUtf8 : "";
        g_testHostTakeDecisionLastTarget = targetCharacterId;
        if (outCharacterId != nullptr) *outCharacterId = 0;
        if (outTargetId != nullptr) *outTargetId = 0;
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (g_testHostTakeDecisionStatus >= 0)
            return static_cast<unsigned char>(g_testHostTakeDecisionStatus);
        if (nameUtf8 == nullptr || nameUtf8[0] == '\0') return 4;
        for (const TestHostDecision& decision : g_testHostDecisions)
        {
            if (decision.name != nameUtf8) continue;
            if (decision.targeted && targetCharacterId == 0) return 8;
            if (targetCharacterId != 0 && targetCharacterId == 9999) return 5;
            if (decision.potential != 1 || decision.allow != 1) return 6;
            if (outCharacterId != nullptr) *outCharacterId = g_testHostGameStatus.playerId;
            if (outTargetId != nullptr) *outTargetId = targetCharacterId;
            return 0;
        }
        const std::string line =
            std::string("decision take '") + nameUtf8 + "': no decision answers that name - 404";
        SayLog(1, reinterpret_cast<const unsigned char*>(line.data()),
               static_cast<int>(line.size()));
        return 4;
    }

    // Stand-in for ABI word 175 ReadCharacter (GET /game/character/{id}). The harness owns one
    // character summary and encodes it in the flat-buffer wire shape the native route writes:
    // a 160-byte header, one int32 offset array per list, then NUL-terminated strings.
    struct TestHostCharacterTitle
    {
        int id = -1;
        std::string name;
        int rank = 0;
    };

    struct TestHostCharacterSummary
    {
        int id = 4242;
        std::string name = "Ada";
        int age = 33;
        int birthday = 10620715;
        int isFemale = 0;
        int isAlive = 1;
        int isLanded = 1;
        int inCommand = 0;
        int tier = 3;
        std::string culture = "norse";
        std::string religion = "catholic";
        TestHostCharacterTitle primaryTitle{108000, "k_norway", 3};
        int liegeId = -1;
        std::string liegeName;
        TestHostCharacterTitle capitalHolding{160001, "c_oslo", 2};
        std::vector<std::string> traits{"genius", "brave"};
        std::vector<std::string> modifiers{"studying_hard"};
        std::vector<std::string> flags{"do_not_disturb"};
        long long wealthQ15 = 150ll * 32768ll;
        int prestigeMilli = 2500;
        int pietyMilli = 1200;
        int scoreMilli = 4300;
        int diplomacy = 8;
        int martial = 9;
        int stewardship = 10;
        int intrigue = 7;
        int learning = 12;
    };

    TestHostCharacterSummary g_testHostCharacter;
    TestHostGrowProbe g_testHostReadCharacterGrow;
    int g_testHostReadCharacterStatus = -1;
    int g_testHostReadCharacterCalls = 0;
    int g_testHostReadCharacterLastId = -1;
    DWORD g_testHostReadCharacterLastThreadId = 0;

    // Stand-in for ABI word 187 ReadCharacterOpinion
    // (GET /game/character/{id}/opinion/{otherId}): the harness owns one pair's opinion total
    // and its active modifier rows and encodes the 32-byte header, 12-byte records and trailing
    // strings the native route writes.
    struct TestHostOpinionModifier
    {
        std::string name;
        int value = 0;
        int count = 1;
    };

    int g_testHostOpinionOtherId = 78;
    int g_testHostOpinionAnswer = 37;
    std::vector<TestHostOpinionModifier> g_testHostOpinionModifiers;
    TestHostGrowProbe g_testHostReadOpinionGrow;
    int g_testHostReadOpinionStatus = -1;
    int g_testHostReadOpinionCalls = 0;
    int g_testHostReadOpinionLastId = -1;
    int g_testHostReadOpinionLastOther = -1;
    DWORD g_testHostReadOpinionLastThreadId = 0;

    void ClearTestHostOpinion()
    {
        g_testHostOpinionOtherId = 78;
        g_testHostOpinionAnswer = 37;
        g_testHostOpinionModifiers.clear();
        g_testHostReadOpinionGrow.Reset();
        g_testHostReadOpinionStatus = -1;
        g_testHostReadOpinionCalls = 0;
        g_testHostReadOpinionLastId = -1;
        g_testHostReadOpinionLastOther = -1;
        g_testHostReadOpinionLastThreadId = 0;
    }

    void ClearTestHostCharacter()
    {
        g_testHostCharacter = TestHostCharacterSummary{};
        g_testHostReadCharacterGrow.Reset();
        g_testHostReadCharacterStatus = -1;
        g_testHostReadCharacterCalls = 0;
        g_testHostReadCharacterLastId = -1;
        g_testHostReadCharacterLastThreadId = 0;
        ClearTestHostOpinion();
    }

    bool TestHostTitlePresent(const TestHostCharacterTitle& title)
    {
        return title.id >= 0 || !title.name.empty();
    }

    unsigned char __cdecl StubReadCharacter(int characterId, void* outBuffer, int outCapacity,
                                            int* outWrittenBytes)
    {
        ++g_testHostReadCharacterCalls;
        g_testHostReadCharacterLastId = characterId;
        g_testHostReadCharacterLastThreadId = GetCurrentThreadId();
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (g_testHostReadCharacterStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadCharacterStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (characterId != g_testHostCharacter.id) return 6;
        if (g_testHostReadCharacterGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        const TestHostCharacterSummary& c = g_testHostCharacter;
        const int traitCount = static_cast<int>(c.traits.size());
        const int modifierCount = static_cast<int>(c.modifiers.size());
        const int flagCount = static_cast<int>(c.flags.size());
        const bool hasPrimary = TestHostTitlePresent(c.primaryTitle);
        const bool hasLiege = c.liegeId >= 0;
        const bool hasCapital = TestHostTitlePresent(c.capitalHolding);
        auto stringBytes = [](const std::string& text)
        {
            return static_cast<int>(text.size()) + 1;
        };
        int required = 160 + (traitCount + modifierCount + flagCount) * 4;
        required += stringBytes(c.name) + stringBytes(c.culture) + stringBytes(c.religion);
        if (hasPrimary) required += stringBytes(c.primaryTitle.name);
        if (hasLiege) required += stringBytes(c.liegeName);
        if (hasCapital) required += stringBytes(c.capitalHolding.name);
        for (const std::string& text : c.traits) required += stringBytes(text);
        for (const std::string& text : c.modifiers) required += stringBytes(text);
        for (const std::string& text : c.flags) required += stringBytes(text);
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;

        unsigned char* buffer = static_cast<unsigned char*>(outBuffer);
        std::memset(buffer, 0, static_cast<size_t>(required));
        auto putInt = [&](int offset, int value)
        {
            std::memcpy(buffer + offset, &value, sizeof(value));
        };
        const int traitArrayAt = 160;
        const int modifierArrayAt = traitArrayAt + traitCount * 4;
        const int flagArrayAt = modifierArrayAt + modifierCount * 4;
        int offset = flagArrayAt + flagCount * 4;
        auto appendString = [&](const std::string& text)
        {
            const int at = offset;
            std::memcpy(buffer + at, text.c_str(), text.size() + 1);
            offset += static_cast<int>(text.size()) + 1;
            return at;
        };
        auto appendList = [&](const std::vector<std::string>& list, int arrayAt)
        {
            for (size_t index = 0; index < list.size(); ++index)
                putInt(arrayAt + static_cast<int>(index) * 4, appendString(list[index]));
        };

        putInt(0, 1);
        putInt(4, 160);
        std::int64_t wealth = static_cast<std::int64_t>(c.wealthQ15);
        std::memcpy(buffer + 8, &wealth, sizeof(wealth));
        putInt(16, c.id);
        putInt(20, c.age);
        putInt(24, c.birthday);
        putInt(28, c.isFemale);
        putInt(32, c.isAlive);
        putInt(36, c.isLanded);
        putInt(40, c.inCommand);
        putInt(44, c.tier);
        putInt(48, c.prestigeMilli);
        putInt(52, c.pietyMilli);
        putInt(56, c.scoreMilli);
        putInt(60, c.diplomacy);
        putInt(64, c.martial);
        putInt(68, c.stewardship);
        putInt(72, c.intrigue);
        putInt(76, c.learning);
        putInt(80, appendString(c.name));
        putInt(84, appendString(c.culture));
        putInt(88, appendString(c.religion));
        putInt(92, hasPrimary ? c.primaryTitle.id : -1);
        putInt(96, hasPrimary ? c.primaryTitle.rank : 0);
        putInt(100, hasPrimary ? appendString(c.primaryTitle.name) : -1);
        putInt(104, hasLiege ? c.liegeId : -1);
        putInt(108, hasLiege ? appendString(c.liegeName) : -1);
        putInt(112, hasCapital ? c.capitalHolding.id : -1);
        putInt(116, hasCapital ? c.capitalHolding.rank : 0);
        putInt(120, hasCapital ? appendString(c.capitalHolding.name) : -1);
        putInt(124, traitCount);
        putInt(128, traitCount > 0 ? traitArrayAt : -1);
        putInt(132, modifierCount);
        putInt(136, modifierCount > 0 ? modifierArrayAt : -1);
        putInt(140, flagCount);
        putInt(144, flagCount > 0 ? flagArrayAt : -1);
        appendList(c.traits, traitArrayAt);
        appendList(c.modifiers, modifierArrayAt);
        appendList(c.flags, flagArrayAt);
        if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
        return 0;
    }

    unsigned char __cdecl StubReadCharacterOpinion(int characterId, int otherId,
                                                   void* outBuffer, int outCapacity,
                                                   int* outWrittenBytes)
    {
        ++g_testHostReadOpinionCalls;
        g_testHostReadOpinionLastId = characterId;
        g_testHostReadOpinionLastOther = otherId;
        g_testHostReadOpinionLastThreadId = GetCurrentThreadId();
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (g_testHostReadOpinionStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadOpinionStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (characterId != g_testHostCharacter.id) return 6;
        if (otherId != g_testHostOpinionOtherId) return 7;
        if (g_testHostReadOpinionGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        const int modifierCount = static_cast<int>(g_testHostOpinionModifiers.size());
        int required = 32 + modifierCount * 12;
        for (const TestHostOpinionModifier& modifier : g_testHostOpinionModifiers)
            required += static_cast<int>(modifier.name.size()) + 1;
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;

        unsigned char* buffer = static_cast<unsigned char*>(outBuffer);
        std::memset(buffer, 0, static_cast<size_t>(required));
        auto putInt = [&](int offset, int value)
        {
            std::memcpy(buffer + offset, &value, sizeof(value));
        };
        putInt(0, 1);
        putInt(4, 32);
        putInt(8, characterId);
        putInt(12, otherId);
        putInt(16, g_testHostOpinionAnswer);
        putInt(20, modifierCount);
        putInt(24, modifierCount > 0 ? 32 : -1);
        int offset = 32 + modifierCount * 12;
        for (int index = 0; index < modifierCount; ++index)
        {
            const TestHostOpinionModifier& modifier =
                g_testHostOpinionModifiers[static_cast<size_t>(index)];
            putInt(32 + index * 12, offset);
            putInt(32 + index * 12 + 4, modifier.value);
            putInt(32 + index * 12 + 8, modifier.count);
            std::memcpy(buffer + offset, modifier.name.c_str(), modifier.name.size() + 1);
            offset += static_cast<int>(modifier.name.size()) + 1;
        }
        if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
        return 0;
    }

    // Stand-ins for ABI words 176 ReadTitle and 177 SetTitleBuilding (GET /game/title/{id},
    // POST /game/title/{id}/building): the harness owns one title summary and encodes the
    // 48-byte header plus building offset array and strings; the write stand-in applies the
    // building change to that summary so the next GET reflects it.
    struct TestHostTitleBuilding
    {
        std::string name;
        bool present = true;
    };

    struct TestHostTitleSummary
    {
        int id = 160001;
        std::string name = "c_oslo";
        int tier = 2;
        int holderId = 42;
        int province = 274;
        std::vector<TestHostTitleBuilding> buildings;
    };

    TestHostTitleSummary g_testHostTitle;
    TestHostGrowProbe g_testHostReadTitleGrow;
    int g_testHostReadTitleStatus = -1;
    int g_testHostSetTitleStatus = -1;
    int g_testHostReadTitleCalls = 0;
    int g_testHostSetTitleCalls = 0;
    DWORD g_testHostReadTitleLastThreadId = 0;
    DWORD g_testHostSetTitleLastThreadId = 0;
    int g_testHostReadTitleLastId = -1;
    int g_testHostReadTitleLastCapital = -1;
    int g_testHostSetTitleLastId = -1;
    int g_testHostSetTitleLastCapital = -1;
    std::string g_testHostSetTitleLastBuilding;
    int g_testHostSetTitleLastAdd = -1;

    void ClearTestHostTitle()
    {
        g_testHostTitle = TestHostTitleSummary{};
        g_testHostReadTitleGrow.Reset();
        g_testHostReadTitleStatus = -1;
        g_testHostSetTitleStatus = -1;
        g_testHostReadTitleCalls = 0;
        g_testHostSetTitleCalls = 0;
        g_testHostReadTitleLastThreadId = 0;
        g_testHostSetTitleLastThreadId = 0;
        g_testHostReadTitleLastId = -1;
        g_testHostReadTitleLastCapital = -1;
        g_testHostSetTitleLastId = -1;
        g_testHostSetTitleLastCapital = -1;
        g_testHostSetTitleLastBuilding.clear();
        g_testHostSetTitleLastAdd = -1;
    }

    unsigned char __cdecl StubReadTitle(int titleId, int capital, void* outBuffer, int outCapacity,
                                        int* outWrittenBytes)
    {
        ++g_testHostReadTitleCalls;
        g_testHostReadTitleLastThreadId = GetCurrentThreadId();
        g_testHostReadTitleLastId = titleId;
        g_testHostReadTitleLastCapital = capital;
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (g_testHostReadTitleStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadTitleStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (capital == 0 && titleId != g_testHostTitle.id) return 6;
        if (g_testHostReadTitleGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        const TestHostTitleSummary& t = g_testHostTitle;
        const int buildingCount = static_cast<int>(t.buildings.size());
        auto stringBytes = [](const std::string& text)
        {
            return static_cast<int>(text.size()) + 1;
        };
        int required = 48 + buildingCount * 4 + stringBytes(t.name);
        for (const TestHostTitleBuilding& building : t.buildings)
            required += stringBytes(building.name);
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;

        unsigned char* buffer = static_cast<unsigned char*>(outBuffer);
        std::memset(buffer, 0, static_cast<size_t>(required));
        auto putInt = [&](int offset, int value)
        {
            std::memcpy(buffer + offset, &value, sizeof(value));
        };
        int offset = 48 + buildingCount * 4;
        auto appendString = [&](const std::string& text)
        {
            const int at = offset;
            std::memcpy(buffer + at, text.c_str(), text.size() + 1);
            offset += static_cast<int>(text.size()) + 1;
            return at;
        };
        const int nameOffset = appendString(t.name);
        for (int index = 0; index < buildingCount; ++index)
            putInt(48 + index * 4, appendString(t.buildings[static_cast<size_t>(index)].name));
        putInt(0, 1);
        putInt(4, 48);
        putInt(8, t.id);
        putInt(12, t.tier);
        putInt(16, t.holderId);
        putInt(20, t.province);
        putInt(24, buildingCount);
        putInt(28, buildingCount > 0 ? 48 : -1);
        putInt(32, nameOffset);
        if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
        return 0;
    }

    unsigned char __cdecl StubSetTitleBuilding(int titleId, int capital, const char* buildingUtf8,
                                               int add, int* outTitleId, int* outPresent)
    {
        ++g_testHostSetTitleCalls;
        g_testHostSetTitleLastThreadId = GetCurrentThreadId();
        g_testHostSetTitleLastId = titleId;
        g_testHostSetTitleLastCapital = capital;
        g_testHostSetTitleLastBuilding = buildingUtf8 != nullptr ? buildingUtf8 : "";
        g_testHostSetTitleLastAdd = add;
        if (outTitleId != nullptr) *outTitleId = 0;
        if (outPresent != nullptr) *outPresent = 0;
        if (g_testHostSetTitleStatus >= 0)
            return static_cast<unsigned char>(g_testHostSetTitleStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (buildingUtf8 == nullptr || buildingUtf8[0] == '\0' || (add != 0 && add != 1))
            return 7;
        if (capital == 0 && titleId != g_testHostTitle.id) return 4;
        const std::string name = buildingUtf8;
        if (name == "no_such_building") return 5;
        int foundIndex = -1;
        for (int index = 0; index < static_cast<int>(g_testHostTitle.buildings.size()); ++index)
        {
            if (g_testHostTitle.buildings[static_cast<size_t>(index)].name == name)
            {
                foundIndex = index;
                break;
            }
        }
        if (add != 0)
        {
            if (foundIndex < 0)
                g_testHostTitle.buildings.push_back({name, true});
            else
                g_testHostTitle.buildings[static_cast<size_t>(foundIndex)].present = true;
        }
        else if (foundIndex >= 0)
        {
            g_testHostTitle.buildings.erase(g_testHostTitle.buildings.begin() + foundIndex);
        }
        bool present = false;
        for (const TestHostTitleBuilding& entry : g_testHostTitle.buildings)
        {
            if (entry.name == name && entry.present) present = true;
        }
        if (outTitleId != nullptr) *outTitleId = g_testHostTitle.id;
        if (outPresent != nullptr) *outPresent = present ? 1 : 0;
        return 0;
    }

    // Stand-in for ABI word 178 ReadRulers (GET /game/rulers): the harness owns a list of ruler
    // summaries and encodes the 24-byte header, 64-byte records and trailing strings; the filters
    // mirror the native route (case-insensitive government definition or group name, independence
    // as -1 any / 0 false / 1 true) and choose from the list without re-sorting it.
    struct TestHostRulerSummary
    {
        int id = 0;
        std::string name;
        int age = 30;
        int isFemale = 0;
        int tier = 3;
        bool independent = true;
        bool isPatrician = false;
        TestHostCharacterTitle primaryTitle;
        int realmId = -1;
        std::string realmName;
        std::string government = "feudal_government";
        std::string governmentGroup = "feudal";
    };

    std::vector<TestHostRulerSummary> g_testHostRulers;
    TestHostGrowProbe g_testHostReadRulersGrow;
    int g_testHostReadRulersStatus = -1;
    int g_testHostReadRulersCalls = 0;
    DWORD g_testHostReadRulersLastThreadId = 0;
    int g_testHostReadRulersLastIndependent = -2;
    int g_testHostReadRulersLastLimit = -1;
    std::string g_testHostReadRulersLastGovernment;
    bool g_testHostReadRulersLastGovernmentNull = false;

    void ClearTestHostRulers()
    {
        g_testHostRulers.clear();
        g_testHostReadRulersGrow.Reset();
        g_testHostReadRulersStatus = -1;
        g_testHostReadRulersCalls = 0;
        g_testHostReadRulersLastThreadId = 0;
        g_testHostReadRulersLastIndependent = -2;
        g_testHostReadRulersLastLimit = -1;
        g_testHostReadRulersLastGovernment.clear();
        g_testHostReadRulersLastGovernmentNull = false;
    }

    bool TestHostEqualsIgnoreCase(const std::string& left, const std::string& right)
    {
        if (left.size() != right.size()) return false;
        for (size_t index = 0; index < left.size(); ++index)
        {
            unsigned char a = static_cast<unsigned char>(left[index]);
            unsigned char b = static_cast<unsigned char>(right[index]);
            if (a >= 'A' && a <= 'Z') a = static_cast<unsigned char>(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = static_cast<unsigned char>(b - 'A' + 'a');
            if (a != b) return false;
        }
        return true;
    }

    unsigned char __cdecl StubReadRulers(const char* governmentUtf8, int independent, int limit,
                                         void* outBuffer, int outCapacity, int* outWrittenBytes)
    {
        ++g_testHostReadRulersCalls;
        g_testHostReadRulersLastThreadId = GetCurrentThreadId();
        g_testHostReadRulersLastGovernmentNull = governmentUtf8 == nullptr;
        g_testHostReadRulersLastGovernment = governmentUtf8 != nullptr ? governmentUtf8 : "";
        g_testHostReadRulersLastIndependent = independent;
        g_testHostReadRulersLastLimit = limit;
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (g_testHostReadRulersStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadRulersStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (limit < 1 || limit > 1000 || (independent != -1 && independent != 0 && independent != 1))
            return 6;
        if (g_testHostReadRulersGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        const std::string query = governmentUtf8 != nullptr ? governmentUtf8 : "";
        std::vector<const TestHostRulerSummary*> matches;
        for (const TestHostRulerSummary& ruler : g_testHostRulers)
        {
            if (independent == 1 && !ruler.independent) continue;
            if (independent == 0 && ruler.independent) continue;
            if (!query.empty() && !TestHostEqualsIgnoreCase(query, ruler.government) &&
                (ruler.governmentGroup == "none" ||
                 !TestHostEqualsIgnoreCase(query, ruler.governmentGroup)))
                continue;
            matches.push_back(&ruler);
        }
        const int total = static_cast<int>(matches.size());
        if (static_cast<int>(matches.size()) > limit)
            matches.resize(static_cast<size_t>(limit));
        const int count = static_cast<int>(matches.size());
        auto stringBytes = [](const std::string& text, bool present)
        {
            return present && !text.empty() ? static_cast<int>(text.size()) + 1 : 0;
        };
        int required = 24 + count * 64;
        for (const TestHostRulerSummary* ruler : matches)
        {
            const bool hasPrimary = TestHostTitlePresent(ruler->primaryTitle);
            const bool hasRealm = ruler->realmId >= 0 || !ruler->realmName.empty();
            required += stringBytes(hasPrimary ? ruler->primaryTitle.name : std::string(), hasPrimary);
            required += stringBytes(hasRealm ? ruler->realmName : std::string(), hasRealm);
            required += stringBytes(ruler->name, true);
            required += stringBytes(ruler->government, true);
            required += stringBytes(ruler->governmentGroup, true);
        }
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;

        unsigned char* buffer = static_cast<unsigned char*>(outBuffer);
        std::memset(buffer, 0, static_cast<size_t>(required));
        auto putInt = [&](int offset, int value)
        {
            std::memcpy(buffer + offset, &value, sizeof(value));
        };
        int offset = 24 + count * 64;
        auto appendString = [&](const std::string& text) -> int
        {
            if (text.empty()) return -1;
            const int at = offset;
            std::memcpy(buffer + at, text.c_str(), text.size() + 1);
            offset += static_cast<int>(text.size()) + 1;
            return at;
        };
        for (int index = 0; index < count; ++index)
        {
            const TestHostRulerSummary& ruler = *matches[static_cast<size_t>(index)];
            const int at = 24 + index * 64;
            const bool hasPrimary = TestHostTitlePresent(ruler.primaryTitle);
            const bool hasRealm = ruler.realmId >= 0 || !ruler.realmName.empty();
            putInt(at + 0, ruler.id);
            putInt(at + 4, ruler.age);
            putInt(at + 8, ruler.isFemale);
            putInt(at + 12, ruler.tier);
            putInt(at + 16, ruler.independent ? 1 : 0);
            putInt(at + 20, ruler.isPatrician ? 1 : 0);
            putInt(at + 24, hasPrimary ? ruler.primaryTitle.id : -1);
            putInt(at + 28, hasPrimary ? ruler.primaryTitle.rank : 0);
            putInt(at + 32, hasPrimary ? appendString(ruler.primaryTitle.name) : -1);
            putInt(at + 36, hasRealm ? ruler.realmId : -1);
            putInt(at + 40, hasRealm ? appendString(ruler.realmName) : -1);
            putInt(at + 44, appendString(ruler.name));
            putInt(at + 48, appendString(ruler.government));
            putInt(at + 52, appendString(ruler.governmentGroup));
        }
        putInt(0, 1);
        putInt(4, 24);
        putInt(8, 64);
        putInt(12, count);
        putInt(16, total);
        putInt(20, 0);
        if (outWrittenBytes != nullptr) *outWrittenBytes = offset;
        return 0;
    }

    // Stand-in for ABI word 179 PlayCharacter (POST /game/character/{id}/play): the harness owns
    // the playable character id/name list; a successful switch updates g_testHostGameStatus's
    // active player (so GET /game/status and the route's reply agree) and records the previous
    // id, an unknown id answers 4 and a forced status returns as set.
    struct TestHostPlayCharacter
    {
        int id = 0;
        std::string name;
    };

    std::vector<TestHostPlayCharacter> g_testHostPlayCharacters;
    int g_testHostPlayStatus = -1;
    int g_testHostPlayCalls = 0;
    int g_testHostPlayLastId = -1;
    int g_testHostPlayPreviousId = -1;
    int g_testHostPlaySwitchedId = -1;
    DWORD g_testHostPlayLastThreadId = 0;

    void ClearTestHostPlay()
    {
        g_testHostPlayCharacters.clear();
        g_testHostPlayStatus = -1;
        g_testHostPlayCalls = 0;
        g_testHostPlayLastId = -1;
        g_testHostPlayPreviousId = -1;
        g_testHostPlaySwitchedId = -1;
        g_testHostPlayLastThreadId = 0;
    }

    unsigned char __cdecl StubPlayCharacter(int characterId, int* outCharacterId)
    {
        ++g_testHostPlayCalls;
        g_testHostPlayLastThreadId = GetCurrentThreadId();
        g_testHostPlayLastId = characterId;
        if (outCharacterId != nullptr) *outCharacterId = 0;
        if (g_testHostPlayStatus >= 0)
            return static_cast<unsigned char>(g_testHostPlayStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (characterId <= 0) return 6;
        for (const TestHostPlayCharacter& character : g_testHostPlayCharacters)
        {
            if (character.id != characterId) continue;
            g_testHostPlayPreviousId = g_testHostGameStatus.playerId;
            g_testHostPlaySwitchedId = character.id;
            g_testHostGameStatus.playerKnown = 1;
            g_testHostGameStatus.playerId = character.id;
            std::snprintf(g_testHostGameStatus.name, sizeof(g_testHostGameStatus.name), "%s",
                          character.name.c_str());
            if (outCharacterId != nullptr) *outCharacterId = character.id;
            return 0;
        }
        return 4;
    }

    // Stand-in for ABI word 181 ReadContent (GET /game/content and /game/content/{kind}): the
    // harness owns the manifest mods/kinds/items/ranges and encodes the same flat buffer the
    // plugin writes (32-byte header, 24-byte mods, 32-byte kinds, 16-byte items and ranges,
    // trailing NUL-terminated UTF-8 strings).
    struct TestHostContentItem
    {
        std::string name;
        int id = -1;
        int stage = 3;
    };

    struct TestHostContentKind
    {
        std::string kind;
        int declared = 0;
        int recorded = 0;
        int applied = 0;
        int appendState = 0;
        std::vector<TestHostContentItem> items;
    };

    struct TestHostContentRange
    {
        std::string name;
        int base = 0;
        int next = 0;
        int kind = 1;
    };

    struct TestHostContentMod
    {
        std::string mod;
        std::vector<TestHostContentKind> kinds;
        std::vector<TestHostContentRange> namespaces;
    };

    std::vector<TestHostContentMod> g_testHostContentMods;
    int g_testHostContentConfigured = 1;
    int g_testHostContentAppendRan = 1;
    int g_testHostContentEventIndexRebuildRan = 0;
    int g_testHostContentEventIndexDirty = 0;
    TestHostGrowProbe g_testHostReadContentGrow;
    int g_testHostReadContentStatus = -1;
    int g_testHostReadContentCalls = 0;
    DWORD g_testHostReadContentLastThreadId = 0;
    std::string g_testHostReadContentLastKind;
    bool g_testHostReadContentLastKindNull = false;

    void ClearTestHostContent()
    {
        g_testHostContentMods.clear();
        g_testHostContentConfigured = 1;
        g_testHostContentAppendRan = 1;
        g_testHostContentEventIndexRebuildRan = 0;
        g_testHostContentEventIndexDirty = 0;
        g_testHostReadContentGrow.Reset();
        g_testHostReadContentStatus = -1;
        g_testHostReadContentCalls = 0;
        g_testHostReadContentLastThreadId = 0;
        g_testHostReadContentLastKind.clear();
        g_testHostReadContentLastKindNull = false;
    }

    // The test host has no content ledger or content window: a content reference is unresolved.
    unsigned char __cdecl StubContentLookup(const char* kindUtf8, const char* nameUtf8,
                                            int* outId)
    {
        (void)kindUtf8;
        (void)nameUtf8;
        if (outId != nullptr) *outId = -1;
        return 0;
    }

    // The test host has no live engine content registry, so a read finds no existing definition
    // and every declaration starts from defaults (status 1 = no existing definition).
    unsigned char __cdecl StubReadContentFields(const char* kindUtf8, const char* nameUtf8,
                                                void* outBuffer, int outCapacity,
                                                int* outWrittenBytes)
    {
        (void)kindUtf8;
        (void)nameUtf8;
        (void)outBuffer;
        (void)outCapacity;
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        return 1;
    }

    // The test host has no sprite-type registry: a declaration is refused and no name is known.
    unsigned char __cdecl StubDeclareSprite(const char* modId, const char* name,
                                            const char* sourceUtf8,
                                            const ck2net::SpriteOptions* options)
    {
        (void)modId;
        (void)name;
        (void)sourceUtf8;
        (void)options;
        return 0;
    }

    unsigned char __cdecl StubHasSprite(const char* name)
    {
        (void)name;
        return 0;
    }

    // The test host has no sprite-type registry, so a read finds no previous definition and the
    // builder starts from its defaults (status 1 = no previous definition).
    unsigned char __cdecl StubReadSpriteOptions(const char* nameUtf8, int* outPlayOnShow,
                                                int* outLoopCount)
    {
        (void)nameUtf8;
        if (outPlayOnShow != nullptr) *outPlayOnShow = 1;
        if (outLoopCount != nullptr) *outLoopCount = -1;
        return 1;
    }

    unsigned char __cdecl StubReadContent(const char* kindUtf8, void* outBuffer, int outCapacity,
                                          int* outWrittenBytes)
    {
        ++g_testHostReadContentCalls;
        g_testHostReadContentLastThreadId = GetCurrentThreadId();
        g_testHostReadContentLastKindNull = kindUtf8 == nullptr;
        g_testHostReadContentLastKind = kindUtf8 != nullptr ? kindUtf8 : "";
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (g_testHostReadContentStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadContentStatus);

        static const char* kCanonicalKinds[] = {
            "events", "event_blocks", "decisions", "buildings", "event_modifiers",
            "opinion_modifiers", "minor_titles", "job_titles", "job_actions",
            "council_positions", "cb_types", "mercenaries", "culture_groups", "cultures",
            "religion_groups", "religions", "religion_modifiers", "law_groups", "laws",
            "governments", "retinue_subunits", "succession_voting", "game_rules", "nicknames",
            "defined_text", "traits", "on_actions", "namespaces",
        };
        const std::string filter = kindUtf8 != nullptr ? kindUtf8 : "";
        if (!filter.empty())
        {
            bool known = false;
            for (const char* canonical : kCanonicalKinds)
            {
                if (filter == canonical) known = true;
            }
            if (!known) return 6;
        }
        if (g_testHostReadContentGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        struct OutMod
        {
            const TestHostContentMod* source = nullptr;
            std::vector<TestHostContentKind> kinds;
        };
        std::vector<OutMod> mods;
        for (const TestHostContentMod& source : g_testHostContentMods)
        {
            OutMod out;
            out.source = &source;
            for (const TestHostContentKind& kind : source.kinds)
            {
                if (!filter.empty() && kind.kind != filter) continue;
                out.kinds.push_back(kind);
            }
            if (!filter.empty() && out.kinds.empty())
            {
                TestHostContentKind zero;
                zero.kind = filter;
                out.kinds.push_back(zero);
            }
            mods.push_back(out);
        }

        int totalKinds = 0;
        int totalItems = 0;
        int totalRanges = 0;
        for (const OutMod& mod : mods)
        {
            totalKinds += static_cast<int>(mod.kinds.size());
            totalRanges += static_cast<int>(mod.source->namespaces.size());
            for (const TestHostContentKind& kind : mod.kinds)
                totalItems += static_cast<int>(kind.items.size());
        }
        const std::size_t modsOffset = 32;
        const std::size_t kindsOffset = modsOffset + mods.size() * 24;
        const std::size_t itemsOffset = kindsOffset + static_cast<std::size_t>(totalKinds) * 32;
        const std::size_t rangesOffset = itemsOffset + static_cast<std::size_t>(totalItems) * 16;
        const std::size_t stringsOffset =
            rangesOffset + static_cast<std::size_t>(totalRanges) * 16;

        std::vector<unsigned char> bytes(stringsOffset, 0);
        auto putInt = [&bytes](std::size_t at, int value) {
            std::memcpy(bytes.data() + at, &value, sizeof(value));
        };
        auto putString = [&bytes](const std::string& text) -> int {
            const int at = static_cast<int>(bytes.size());
            if (!text.empty()) bytes.insert(bytes.end(), text.begin(), text.end());
            bytes.push_back(0);
            return at;
        };
        std::size_t kindCursor = kindsOffset;
        std::size_t itemCursor = itemsOffset;
        std::size_t rangeCursor = rangesOffset;
        for (std::size_t index = 0; index < mods.size(); ++index)
        {
            const OutMod& mod = mods[index];
            const std::size_t record = modsOffset + index * 24;
            putInt(record + 0, putString(mod.source->mod));
            putInt(record + 4, static_cast<int>(mod.kinds.size()));
            putInt(record + 8, static_cast<int>(kindCursor));
            putInt(record + 12, static_cast<int>(mod.source->namespaces.size()));
            putInt(record + 16, static_cast<int>(rangeCursor));
            putInt(record + 20, 0);
            for (const TestHostContentKind& kind : mod.kinds)
            {
                const std::size_t at = kindCursor;
                kindCursor += 32;
                putInt(at + 0, putString(kind.kind));
                putInt(at + 4, kind.declared);
                putInt(at + 8, kind.recorded);
                putInt(at + 12, kind.applied);
                putInt(at + 16, static_cast<int>(kind.items.size()));
                putInt(at + 20, static_cast<int>(itemCursor));
                putInt(at + 24, kind.appendState);
                putInt(at + 28, 0);
                for (const TestHostContentItem& item : kind.items)
                {
                    putInt(itemCursor + 0, putString(item.name));
                    putInt(itemCursor + 4, item.id);
                    putInt(itemCursor + 8, item.stage);
                    putInt(itemCursor + 12, 0);
                    itemCursor += 16;
                }
            }
            for (const TestHostContentRange& range : mod.source->namespaces)
            {
                putInt(rangeCursor + 0, putString(range.name));
                putInt(rangeCursor + 4, range.base);
                putInt(rangeCursor + 8, range.next);
                putInt(rangeCursor + 12, range.kind);
                rangeCursor += 16;
            }
        }
        putInt(0, 1);
        putInt(4, 32);
        putInt(8, static_cast<int>(mods.size()));
        putInt(12, static_cast<int>(modsOffset));
        putInt(16, g_testHostContentConfigured);
        putInt(20, g_testHostContentAppendRan);
        putInt(24, g_testHostContentEventIndexRebuildRan);
        putInt(28, g_testHostContentEventIndexDirty);

        const int required = static_cast<int>(bytes.size());
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;
        std::memcpy(outBuffer, bytes.data(), static_cast<std::size_t>(required));
        return 0;
    }

    // Stand-in for ABI word 182 ReadGameRules (GET /game/gamerules and /game/gamerules/{name}):
    // the harness owns the rules and options and encodes the flat buffer (24-byte header,
    // 48-byte rule records, 24-byte option records, trailing NUL-terminated UTF-8 strings).
    struct TestHostRuleOption
    {
        std::string name;
        int id = 0;
        std::string text;
        std::string desc;
        bool achievements = true;
        bool altStartAchievements = true;
    };

    struct TestHostRule
    {
        std::string name;
        int ruleId = 0;
        std::string title;
        std::string dlc;
        bool active = true;
        int valueId = -1;
        int valueIndex = -1;
        std::string value;
        std::string valueText;
        std::vector<TestHostRuleOption> options;
    };

    std::vector<TestHostRule> g_testHostRules;
    TestHostGrowProbe g_testHostReadGameRulesGrow;
    int g_testHostReadGameRulesStatus = -1;
    int g_testHostReadGameRulesCalls = 0;
    DWORD g_testHostReadGameRulesLastThreadId = 0;
    std::string g_testHostReadGameRulesLastName;
    bool g_testHostReadGameRulesLastNameNull = false;

    void ClearTestHostRules()
    {
        g_testHostRules.clear();
        g_testHostReadGameRulesGrow.Reset();
        g_testHostReadGameRulesStatus = -1;
        g_testHostReadGameRulesCalls = 0;
        g_testHostReadGameRulesLastThreadId = 0;
        g_testHostReadGameRulesLastName.clear();
        g_testHostReadGameRulesLastNameNull = false;
    }

    unsigned char __cdecl StubReadGameRules(const char* nameUtf8, void* outBuffer, int outCapacity,
                                            int* outWrittenBytes)
    {
        ++g_testHostReadGameRulesCalls;
        g_testHostReadGameRulesLastThreadId = GetCurrentThreadId();
        g_testHostReadGameRulesLastNameNull = nameUtf8 == nullptr;
        g_testHostReadGameRulesLastName = nameUtf8 != nullptr ? nameUtf8 : "";
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (g_testHostReadGameRulesStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadGameRulesStatus);

        const std::string filter = nameUtf8 != nullptr ? nameUtf8 : "";
        std::vector<const TestHostRule*> rules;
        for (const TestHostRule& rule : g_testHostRules)
        {
            if (!filter.empty() && rule.name != filter) continue;
            rules.push_back(&rule);
        }
        if (!filter.empty() && rules.empty()) return 7;
        if (g_testHostReadGameRulesGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        std::size_t totalOptions = 0;
        for (const TestHostRule* rule : rules) totalOptions += rule->options.size();
        const std::size_t rulesOffset = 24;
        const std::size_t optionsOffset = rulesOffset + rules.size() * 48;
        const std::size_t stringsOffset = optionsOffset + totalOptions * 24;

        std::vector<unsigned char> bytes(stringsOffset, 0);
        auto putInt = [&bytes](std::size_t at, int value) {
            std::memcpy(bytes.data() + at, &value, sizeof(value));
        };
        auto putString = [&bytes](const std::string& text) -> int {
            if (text.empty()) return -1;
            const int at = static_cast<int>(bytes.size());
            bytes.insert(bytes.end(), text.begin(), text.end());
            bytes.push_back(0);
            return at;
        };
        putInt(0, 1);
        putInt(4, 24);
        putInt(8, 48);
        putInt(12, 24);
        putInt(16, static_cast<int>(rules.size()));
        putInt(20, static_cast<int>(rulesOffset));
        std::size_t optionCursor = optionsOffset;
        for (std::size_t index = 0; index < rules.size(); ++index)
        {
            const TestHostRule& rule = *rules[index];
            const std::size_t at = rulesOffset + index * 48;
            putInt(at + 0, putString(rule.name));
            putInt(at + 4, rule.ruleId);
            putInt(at + 8, putString(rule.title));
            putInt(at + 12, putString(rule.dlc));
            putInt(at + 16, rule.valueId);
            putInt(at + 20, rule.valueIndex);
            putInt(at + 24, putString(rule.value));
            putInt(at + 28, putString(rule.valueText));
            putInt(at + 32, static_cast<int>(rule.options.size()));
            putInt(at + 36, rule.options.empty() ? -1 : static_cast<int>(optionCursor));
            putInt(at + 40, rule.active ? 1 : 0);
            putInt(at + 44, 0);
            for (const TestHostRuleOption& option : rule.options)
            {
                putInt(optionCursor + 0, option.id);
                putInt(optionCursor + 4, putString(option.name));
                putInt(optionCursor + 8, putString(option.text));
                putInt(optionCursor + 12, putString(option.desc));
                bytes[optionCursor + 16] = option.achievements ? 1 : 0;
                bytes[optionCursor + 17] = option.altStartAchievements ? 1 : 0;
                putInt(optionCursor + 20, 0);
                optionCursor += 24;
            }
        }
        const int required = static_cast<int>(bytes.size());
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;
        std::memcpy(outBuffer, bytes.data(), static_cast<std::size_t>(required));
        return 0;
    }

    // Stand-in for ABI word 183 ReadDlc (GET /game/dlc and /game/dlc/{name}): the harness owns
    // the list and active flags; the single-name form mirrors the clause's three aliases.
    struct TestHostDlc
    {
        std::string name;
        bool active = false;
    };

    std::vector<TestHostDlc> g_testHostDlcs;
    TestHostGrowProbe g_testHostReadDlcGrow;
    int g_testHostReadDlcStatus = -1;
    int g_testHostReadDlcCalls = 0;
    DWORD g_testHostReadDlcLastThreadId = 0;
    std::string g_testHostReadDlcLastName;
    bool g_testHostReadDlcLastNameNull = false;

    void ClearTestHostDlc()
    {
        g_testHostDlcs.clear();
        g_testHostReadDlcGrow.Reset();
        g_testHostReadDlcStatus = -1;
        g_testHostReadDlcCalls = 0;
        g_testHostReadDlcLastThreadId = 0;
        g_testHostReadDlcLastName.clear();
        g_testHostReadDlcLastNameNull = false;
    }

    std::string TestHostCanonicalDlc(const std::string& requested)
    {
        if (requested == "Reapers") return "The Reaper's Due";
        if (requested == "Mystics") return "Monks And Mystics";
        if (requested == "Monks and Mystics") return "Monks And Mystics";
        return requested;
    }

    unsigned char __cdecl StubReadDlc(const char* nameUtf8, void* outBuffer, int outCapacity,
                                      int* outWrittenBytes)
    {
        ++g_testHostReadDlcCalls;
        g_testHostReadDlcLastThreadId = GetCurrentThreadId();
        g_testHostReadDlcLastNameNull = nameUtf8 == nullptr;
        g_testHostReadDlcLastName = nameUtf8 != nullptr ? nameUtf8 : "";
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (g_testHostReadDlcStatus >= 0)
            return static_cast<unsigned char>(g_testHostReadDlcStatus);

        const std::string filter = nameUtf8 != nullptr ? nameUtf8 : "";
        const std::string wanted = filter.empty() ? std::string() : TestHostCanonicalDlc(filter);
        std::vector<const TestHostDlc*> entries;
        for (const TestHostDlc& entry : g_testHostDlcs)
        {
            if (!wanted.empty() && entry.name != wanted) continue;
            entries.push_back(&entry);
        }
        if (!wanted.empty() && entries.empty()) return 7;
        if (g_testHostReadDlcGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        const std::size_t recordsOffset = 20;
        const std::size_t stringsOffset = recordsOffset + entries.size() * 12;
        std::vector<unsigned char> bytes(stringsOffset, 0);
        auto putInt = [&bytes](std::size_t at, int value) {
            std::memcpy(bytes.data() + at, &value, sizeof(value));
        };
        auto putString = [&bytes](const std::string& text) -> int {
            if (text.empty()) return -1;
            const int at = static_cast<int>(bytes.size());
            bytes.insert(bytes.end(), text.begin(), text.end());
            bytes.push_back(0);
            return at;
        };
        putInt(0, 1);
        putInt(4, 20);
        putInt(8, 12);
        putInt(12, static_cast<int>(entries.size()));
        putInt(16, static_cast<int>(recordsOffset));
        for (std::size_t index = 0; index < entries.size(); ++index)
        {
            const std::size_t at = recordsOffset + index * 12;
            putInt(at + 0, putString(entries[index]->name));
            putInt(at + 4, entries[index]->active ? 1 : 0);
            putInt(at + 8, 0);
        }
        const int required = static_cast<int>(bytes.size());
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;
        std::memcpy(outBuffer, bytes.data(), static_cast<std::size_t>(required));
        return 0;
    }

    // Stand-in for ABI word 185 MinorTitleRoute (GET /game/minor-titles,
    // GET /game/character/{id}/minor-titles and POST /game/character/{id}/minor-title): the
    // harness owns the declared titles, each holder list and the known characters; the buffer
    // encode mirrors the native flat wire and a write mutates the holder list so the next read
    // reflects it.
    struct TestHostMinorTitle
    {
        std::string name;
        int ordinal = 0;
        bool allowedToHold = true;
        bool allowedToGrant = true;
        std::vector<int> heldBy;
    };

    std::vector<TestHostMinorTitle> g_testHostMinorTitles;
    std::vector<int> g_testHostMinorTitleCharacters;
    TestHostGrowProbe g_testHostMinorTitleGrow;
    int g_testHostMinorTitleStatus = -1;
    int g_testHostMinorTitleCalls = 0;
    DWORD g_testHostMinorTitleLastThreadId = 0;
    int g_testHostMinorTitleLastOperation = -1;
    int g_testHostMinorTitleLastCharacter = -1;
    std::string g_testHostMinorTitleLastName;
    bool g_testHostMinorTitleLastNameNull = false;
    int g_testHostMinorTitleLastGrant = -1;

    void ClearTestHostMinorTitles()
    {
        g_testHostMinorTitles.clear();
        g_testHostMinorTitleCharacters.clear();
        g_testHostMinorTitleGrow.Reset();
        g_testHostMinorTitleStatus = -1;
        g_testHostMinorTitleCalls = 0;
        g_testHostMinorTitleLastThreadId = 0;
        g_testHostMinorTitleLastOperation = -1;
        g_testHostMinorTitleLastCharacter = -1;
        g_testHostMinorTitleLastName.clear();
        g_testHostMinorTitleLastNameNull = false;
        g_testHostMinorTitleLastGrant = -1;
    }

    bool TestHostMinorTitleHeld(const TestHostMinorTitle& title, int characterId)
    {
        for (int holder : title.heldBy)
        {
            if (holder == characterId) return true;
        }
        return false;
    }

    bool TestHostKnowsMinorTitleCharacter(int characterId)
    {
        for (int known : g_testHostMinorTitleCharacters)
        {
            if (known == characterId) return true;
        }
        return false;
    }

    unsigned char __cdecl StubMinorTitleRoute(int operation, int characterId,
                                              const char* titleUtf8, int grant,
                                              void* outBuffer, int outCapacity,
                                              int* outWrittenBytes, int* outOrdinal,
                                              int* outHeld)
    {
        ++g_testHostMinorTitleCalls;
        g_testHostMinorTitleLastThreadId = GetCurrentThreadId();
        g_testHostMinorTitleLastOperation = operation;
        g_testHostMinorTitleLastCharacter = characterId;
        g_testHostMinorTitleLastNameNull = titleUtf8 == nullptr;
        g_testHostMinorTitleLastName = titleUtf8 != nullptr ? titleUtf8 : "";
        g_testHostMinorTitleLastGrant = grant;
        if (outWrittenBytes != nullptr) *outWrittenBytes = 0;
        if (outOrdinal != nullptr) *outOrdinal = 0;
        if (outHeld != nullptr) *outHeld = 0;
        if (g_testHostMinorTitleStatus >= 0)
            return static_cast<unsigned char>(g_testHostMinorTitleStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (operation < 0 || operation > 2) return 8;

        if (operation == 2)
        {
            if (characterId <= 0 || titleUtf8 == nullptr || titleUtf8[0] == '\0' ||
                (grant != 0 && grant != 1))
                return 8;
            if (!TestHostKnowsMinorTitleCharacter(characterId)) return 6;
            const std::string wanted = titleUtf8;
            TestHostMinorTitle* found = nullptr;
            for (TestHostMinorTitle& title : g_testHostMinorTitles)
            {
                if (title.name == wanted)
                {
                    found = &title;
                    break;
                }
            }
            if (found == nullptr) return 7;
            if (grant != 0)
            {
                if (!TestHostMinorTitleHeld(*found, characterId))
                    found->heldBy.push_back(characterId);
            }
            else
            {
                for (std::size_t index = 0; index < found->heldBy.size(); ++index)
                {
                    if (found->heldBy[index] == characterId)
                    {
                        found->heldBy.erase(found->heldBy.begin() +
                                             static_cast<std::vector<int>::difference_type>(index));
                        break;
                    }
                }
            }
            if (outOrdinal != nullptr) *outOrdinal = found->ordinal;
            if (outHeld != nullptr) *outHeld = TestHostMinorTitleHeld(*found, characterId) ? 1 : 0;
            return 0;
        }

        if (operation == 1)
        {
            if (characterId <= 0) return 8;
            if (!TestHostKnowsMinorTitleCharacter(characterId)) return 6;
        }
        if (g_testHostMinorTitleGrow.Refuse(outCapacity, outWrittenBytes)) return 4;

        std::vector<const TestHostMinorTitle*> entries;
        for (const TestHostMinorTitle& title : g_testHostMinorTitles)
        {
            if (operation == 1 && !TestHostMinorTitleHeld(title, characterId)) continue;
            entries.push_back(&title);
        }
        const std::size_t recordsOffset = 24;
        const std::size_t stringsOffset = recordsOffset + entries.size() * 16;
        std::vector<unsigned char> bytes(stringsOffset, 0);
        auto putInt = [&bytes](std::size_t at, int value) {
            std::memcpy(bytes.data() + at, &value, sizeof(value));
        };
        auto putString = [&bytes](const std::string& text) -> int {
            if (text.empty()) return -1;
            const int at = static_cast<int>(bytes.size());
            bytes.insert(bytes.end(), text.begin(), text.end());
            bytes.push_back(0);
            return at;
        };
        putInt(0, 1);
        putInt(4, 24);
        putInt(8, 16);
        putInt(12, static_cast<int>(entries.size()));
        putInt(16, static_cast<int>(recordsOffset));
        putInt(20, operation == 1 ? characterId : 0);
        for (std::size_t index = 0; index < entries.size(); ++index)
        {
            const std::size_t at = recordsOffset + index * 16;
            putInt(at + 0, putString(entries[index]->name));
            putInt(at + 4, entries[index]->ordinal);
            putInt(at + 8, entries[index]->allowedToHold ? 1 : 0);
            putInt(at + 12, entries[index]->allowedToGrant ? 1 : 0);
        }
        const int required = static_cast<int>(bytes.size());
        if (outWrittenBytes != nullptr) *outWrittenBytes = required;
        if (outBuffer == nullptr || outCapacity < required) return 4;
        std::memcpy(outBuffer, bytes.data(), static_cast<std::size_t>(required));
        return 0;
    }

    // Stand-in for ABI word 168 CaptureScreenshot (POST /game/screenshot): a tiny op state
    // machine mirroring the native contract. A submit arms a job and the first poll completes it
    // with the mode's dimensions (native = the configured source dims); overrides inject the
    // submit/poll statuses the route maps (busy, renderer unavailable, device lost, capture/write
    // failure, path refused). The thread, mode and path of each call are recorded.
    int g_testHostScreenshotNextJobId = 1;
    int g_testHostScreenshotPhase = 0;  // 0 idle, 1 armed
    int g_testHostScreenshotJobId = 0;
    int g_testHostScreenshotJobMode = 0;
    int g_testHostScreenshotSourceWidth = 1920;
    int g_testHostScreenshotSourceHeight = 1080;
    int g_testHostScreenshotSubmitStatus = -1;
    int g_testHostScreenshotPollStatus = -1;
    int g_testHostScreenshotHoldPending = 0;
    bool g_testHostScreenshotHoldPumpOnSubmit = false;
    int g_testHostScreenshotJobEncoding = 0;
    int g_testHostScreenshotLastCancelStatus = -1;
    int g_testHostScreenshotSubmitCalls = 0;
    int g_testHostScreenshotPollCalls = 0;
    int g_testHostScreenshotCancelCalls = 0;
    DWORD g_testHostScreenshotLastThreadId = 0;
    DWORD g_testHostScreenshotLastSubmitThreadId = 0;
    int g_testHostScreenshotLastMode = -1;
    std::string g_testHostScreenshotLastPath;

    unsigned char __cdecl StubCaptureScreenshot(int op, int jobId, int mode,
                                                const char* pathUtf8, int* out)
    {
        g_testHostScreenshotLastThreadId = GetCurrentThreadId();
        if (out != nullptr)
        {
            for (int index = 0; index < 8; ++index) out[index] = 0;
        }
        if (op == 0)
        {
            ++g_testHostScreenshotSubmitCalls;
            g_testHostScreenshotLastSubmitThreadId = GetCurrentThreadId();
            g_testHostScreenshotLastMode = mode;
            g_testHostScreenshotLastPath = pathUtf8 != nullptr ? pathUtf8 : "";
            if (g_testHostScreenshotSubmitStatus >= 0)
                return static_cast<unsigned char>(g_testHostScreenshotSubmitStatus);
            if (out == nullptr || mode < 0 || mode > 2) return 2;
            if (g_testHostScreenshotPhase == 1) return 1;
            g_testHostScreenshotJobId = g_testHostScreenshotNextJobId++;
            g_testHostScreenshotJobMode = mode;
            g_testHostScreenshotJobEncoding = 0;
            g_testHostScreenshotPhase = 1;
            if (g_testHostScreenshotHoldPumpOnSubmit) g_testHostPumpHold.store(true);
            out[0] = g_testHostScreenshotJobId;
            return 0;
        }
        if (op == 1)
        {
            ++g_testHostScreenshotPollCalls;
            if (g_testHostScreenshotHoldPending != 0)
            {
                if (g_testHostScreenshotPhase != 1 || jobId != g_testHostScreenshotJobId) return 2;
                g_testHostScreenshotJobEncoding = 1;
                return 1;
            }
            if (g_testHostScreenshotPollStatus >= 0)
            {
                if (g_testHostScreenshotPhase == 1) g_testHostScreenshotPhase = 0;
                return static_cast<unsigned char>(g_testHostScreenshotPollStatus);
            }
            if (out == nullptr) return 2;
            if (g_testHostScreenshotPhase != 1 || jobId != g_testHostScreenshotJobId) return 2;
            int width = 0;
            int height = 0;
            if (g_testHostScreenshotJobMode == 1)
            {
                width = 1280;
                height = 720;
            }
            else if (g_testHostScreenshotJobMode == 2)
            {
                width = 1920;
                height = 1080;
            }
            else
            {
                width = g_testHostScreenshotSourceWidth;
                height = g_testHostScreenshotSourceHeight;
            }
            out[0] = jobId;
            out[1] = width;
            out[2] = height;
            out[3] = g_testHostScreenshotSourceWidth;
            out[4] = g_testHostScreenshotSourceHeight;
            out[5] = 4096;
            out[6] = g_testHostScreenshotJobMode;
            out[7] = 0;
            g_testHostScreenshotPhase = 0;
            return 0;
        }
        if (op == 2)
        {
            ++g_testHostScreenshotCancelCalls;
            if (g_testHostScreenshotPhase == 1 && jobId == g_testHostScreenshotJobId)
            {
                const int status = g_testHostScreenshotJobEncoding != 0 ? 2 : 0;
                g_testHostScreenshotPhase = 0;
                g_testHostScreenshotJobEncoding = 0;
                g_testHostScreenshotLastCancelStatus = status;
                return static_cast<unsigned char>(status);
            }
            g_testHostScreenshotLastCancelStatus = 1;
            return 1;
        }
        return 2;
    }

    // Stand-in for ABI word 166 LauncherPlay (POST /game/launch): derives the status from the
    // harness phase, remembers an accepted launch so a rapid second call answers 3 like the
    // native idempotency guard, and records the thread it ran on.
    int g_testHostLaunchStatus = -1;  // -1 derives from the phase; otherwise the status byte returned
    bool g_testHostLaunchAccepted = false;
    int g_testHostLaunchCalls = 0;
    int g_testHostLaunchAcceptedCount = 0;
    DWORD g_testHostLaunchLastThreadId = 0;

    unsigned char __cdecl StubLauncherPlay()
    {
        ++g_testHostLaunchCalls;
        g_testHostLaunchLastThreadId = GetCurrentThreadId();
        if (g_testHostLaunchStatus >= 0)
            return static_cast<unsigned char>(g_testHostLaunchStatus);
        if (g_testHostGameStatus.phase == 1)
        {
            if (g_testHostLaunchAccepted) return 3;
            g_testHostLaunchAccepted = true;
            ++g_testHostLaunchAcceptedCount;
            return 0;
        }
        if (g_testHostGameStatus.phase == 2 || g_testHostGameStatus.phase == 3) return 1;
        return 2;
    }

    // Stand-in for ABI word 162 FireEventForPlayer: resolves a name the host's own event
    // registration recorded, fires its immediate body, and answers the status byte the native
    // function documents. The phase, player and thread are observed by the HTTP harness.
    int g_eventRouteCalls = 0;
    int g_eventRouteCharacterCalls = 0;
    int g_eventRouteFires = 0;
    int g_eventRouteLastEventId = -1;
    int g_eventRouteLastCharacterId = -1;
    int g_eventRouteLastController = -1;
    DWORD g_eventRouteLastThreadId = 0;
    std::string g_eventRouteLastName;
    std::vector<int> g_testHostEventCharacterIds;
    int g_eventRouteStatusOverride = -1;

    unsigned char FireStubEvent(const char* name, int receiverId, int* outEventId,
                                int* outCharacterId)
    {
        const std::string key = name != nullptr ? name : "?";
        for (const HostRegisteredEvent& event : g_hostRegisteredEvents)
        {
            if (event.name != key) continue;
            ++g_eventRouteFires;
            g_eventRouteLastName = key;
            g_eventRouteLastEventId = event.id;
            g_eventRouteLastCharacterId = receiverId;
            if (outEventId != nullptr) *outEventId = event.id;
            if (outCharacterId != nullptr) *outCharacterId = receiverId;
            for (const EventImmediate& immediate : g_eventImmediates)
            {
                if (immediate.name != key) continue;
                auto body = reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(
                    immediate.body);
                if (body == nullptr) break;
                ++g_eventImmediateCalls;
                body(FakeCharacter, nullptr, immediate.state);
                break;
            }
            return 0;
        }
        const std::string line =
            "event fire '" + key + "': no event answers that namespace and id - 404";
        SayLog(1, reinterpret_cast<const unsigned char*>(line.data()),
               static_cast<int>(line.size()));
        return 4;
    }

    unsigned char __cdecl StubFireEventForPlayer(const char* name, int* outEventId,
                                                 int* outCharacterId)
    {
        ++g_eventRouteCalls;
        g_eventRouteLastThreadId = GetCurrentThreadId();
        if (outEventId != nullptr) *outEventId = 0;
        if (outCharacterId != nullptr) *outCharacterId = 0;
        if (g_eventRouteStatusOverride >= 0)
            return static_cast<unsigned char>(g_eventRouteStatusOverride);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (g_testHostGameStatus.playerKnown == 0) return 5;
        return FireStubEvent(name, g_testHostGameStatus.playerId, outEventId, outCharacterId);
    }

    // Stand-in for ABI word 180 FireEventForCharacter (targeted POST /game/event/{namespace}/{id}):
    // the harness lists the live character ids; an unknown id answers 9 and a negative id 10, and
    // a successful fire records the receiver id as the route's character.
    unsigned char __cdecl StubFireEventForCharacter(const char* name, int characterId,
                                                    int* outEventId, int* outCharacterId)
    {
        ++g_eventRouteCalls;
        ++g_eventRouteCharacterCalls;
        g_eventRouteLastThreadId = GetCurrentThreadId();
        if (outEventId != nullptr) *outEventId = 0;
        if (outCharacterId != nullptr) *outCharacterId = 0;
        if (g_eventRouteStatusOverride >= 0)
            return static_cast<unsigned char>(g_eventRouteStatusOverride);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (characterId < 0) return 10;
        if (characterId == 0)
        {
            if (g_testHostGameStatus.playerKnown == 0) return 5;
            return FireStubEvent(name, g_testHostGameStatus.playerId, outEventId,
                                 outCharacterId);
        }
        bool known = false;
        for (int id : g_testHostEventCharacterIds)
        {
            if (id == characterId)
            {
                known = true;
                break;
            }
        }
        if (!known)
        {
            const std::string key = name != nullptr ? name : "?";
            const std::string line = "event fire '" + key + "': no live character with id " +
                                     std::to_string(characterId) + " - 404";
            SayLog(1, reinterpret_cast<const unsigned char*>(line.data()),
                   static_cast<int>(line.size()));
            return 9;
        }
        return FireStubEvent(name, characterId, outEventId, outCharacterId);
    }

    // Stand-in for ABI word 192 FireEventWithController (POST /game/event/{namespace}/{id}):
    // records the controller code, treats characterId 0 as the active player and a positive id
    // as a listed target (unknown answers 9), and answers the phase/status overrides the route
    // tests use.
    unsigned char __cdecl StubFireEventWithController(const char* name, int characterId,
                                                      int controller, int* outEventId,
                                                      int* outCharacterId)
    {
        ++g_eventRouteCalls;
        if (characterId > 0) ++g_eventRouteCharacterCalls;
        g_eventRouteLastController = controller;
        g_eventRouteLastThreadId = GetCurrentThreadId();
        if (outEventId != nullptr) *outEventId = 0;
        if (outCharacterId != nullptr) *outCharacterId = 0;
        if (g_eventRouteStatusOverride >= 0)
            return static_cast<unsigned char>(g_eventRouteStatusOverride);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (controller < 0 || controller > 2) return 10;
        if (characterId < 0) return 10;
        if (characterId == 0)
        {
            if (g_testHostGameStatus.playerKnown == 0) return 5;
            return FireStubEvent(name, g_testHostGameStatus.playerId, outEventId,
                                 outCharacterId);
        }
        bool known = false;
        for (int id : g_testHostEventCharacterIds)
        {
            if (id == characterId)
            {
                known = true;
                break;
            }
        }
        if (!known)
        {
            const std::string key = name != nullptr ? name : "?";
            const std::string line = "event fire '" + key + "': no live character with id " +
                                     std::to_string(characterId) + " - 404";
            SayLog(1, reinterpret_cast<const unsigned char*>(line.data()),
                   static_cast<int>(line.size()));
            return 9;
        }
        return FireStubEvent(name, characterId, outEventId, outCharacterId);
    }

    // Stand-in for ABI word 184 ConsoleCommand (POST /game/console): the harness records the
    // command and the thread, answers the phase codes and scripts one reply: "nonsense" answers 4
    // with the engine's "Unknown command", "gold <n>" answers 0 with "Added <n> gold", anything
    // else answers 0 with "ran <command>". g_testConsoleStatus forces a status byte and
    // g_testConsoleRequired forces an output of that many bytes.
    int g_testConsoleStatus = -1;
    int g_testConsoleCalls = 0;
    DWORD g_testConsoleLastThreadId = 0;
    int g_testConsoleLastCapacity = 0;
    int g_testConsoleRequired = 0;
    std::string g_testConsoleLastCommand;

    void ClearTestHostConsole()
    {
        g_testConsoleStatus = -1;
        g_testConsoleCalls = 0;
        g_testConsoleLastThreadId = 0;
        g_testConsoleLastCapacity = 0;
        g_testConsoleRequired = 0;
        g_testConsoleLastCommand.clear();
    }

    unsigned char __cdecl StubConsoleCommand(const char* commandUtf8, char* outputUtf8,
                                             int outputCapacity, int* outOutputBytes)
    {
        ++g_testConsoleCalls;
        g_testConsoleLastThreadId = GetCurrentThreadId();
        g_testConsoleLastCapacity = outputCapacity;
        g_testConsoleLastCommand = commandUtf8 != nullptr ? commandUtf8 : "";
        if (outOutputBytes != nullptr) *outOutputBytes = 0;
        if (outputUtf8 != nullptr && outputCapacity > 0) outputUtf8[0] = '\0';
        if (g_testConsoleStatus >= 0)
            return static_cast<unsigned char>(g_testConsoleStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        if (commandUtf8 == nullptr || commandUtf8[0] == '\0') return 7;

        std::string text;
        unsigned char status = 0;
        if (g_testConsoleRequired > 0)
        {
            text.assign(static_cast<size_t>(g_testConsoleRequired), 'x');
        }
        else if (g_testConsoleLastCommand == "nonsense")
        {
            text = "Unknown command";
            status = 4;
        }
        else if (g_testConsoleLastCommand.rfind("gold ", 0) == 0)
        {
            text = "Added " + g_testConsoleLastCommand.substr(5) + " gold";
        }
        else
        {
            text = "ran " + g_testConsoleLastCommand;
        }
        const int required = static_cast<int>(text.size());
        if (outOutputBytes != nullptr) *outOutputBytes = required;
        if (outputUtf8 == nullptr || outputCapacity < required + 1) return 8;
        if (required > 0) std::memcpy(outputUtf8, text.data(), static_cast<size_t>(required));
        outputUtf8[required] = '\0';
        return status;
    }

    // Stand-ins for ABI words 190 QuitGame (POST /game/quit) and 191 ReturnToMenu
    // (POST /game/return-to-menu): mirror the native arm/commit contract and phase mapping;
    // record the pump thread and job separation so the HTTP harness proves the 200 is written
    // before the exit commit runs.
    int g_testHostQuitStatus = -1;  // -1 derives from the phase; otherwise the status byte returned
    bool g_testHostQuitSignalAvailable = true;
    bool g_testHostQuitArmed = false;
    bool g_testHostHoldPumpOnArm = false;
    int g_testHostQuitCalls = 0;
    int g_testHostQuitArmCalls = 0;
    int g_testHostQuitCommitCalls = 0;
    int g_testHostQuitPushCalls = 0;
    int g_testHostQuitLastOp = -1;
    int g_testHostQuitArmDrain = -1;
    int g_testHostQuitCommitDrain = -1;
    DWORD g_testHostQuitLastThreadId = 0;

    void ClearTestHostQuit()
    {
        g_testHostQuitStatus = -1;
        g_testHostQuitSignalAvailable = true;
        g_testHostQuitArmed = false;
        g_testHostHoldPumpOnArm = false;
        g_testHostQuitCalls = 0;
        g_testHostQuitArmCalls = 0;
        g_testHostQuitCommitCalls = 0;
        g_testHostQuitPushCalls = 0;
        g_testHostQuitLastOp = -1;
        g_testHostQuitArmDrain = -1;
        g_testHostQuitCommitDrain = -1;
        g_testHostQuitLastThreadId = 0;
        g_testHostPumpHold.store(false);
        TestHostWakePump();
    }

    unsigned char __cdecl StubQuitGame(int op)
    {
        ++g_testHostQuitCalls;
        g_testHostQuitLastThreadId = GetCurrentThreadId();
        g_testHostQuitLastOp = op;
        if (g_testHostQuitStatus >= 0)
            return static_cast<unsigned char>(g_testHostQuitStatus);
        if (op == 0)
        {
            ++g_testHostQuitArmCalls;
            g_testHostQuitArmDrain = g_testGameWorkDrained;
            if (g_testHostGameStatus.phase == 0) return 2;
            if (!g_testHostQuitSignalAvailable) return 3;
            if (g_testHostQuitArmed) return 1;
            g_testHostQuitArmed = true;
            if (g_testHostHoldPumpOnArm) g_testHostPumpHold.store(true);
            return 0;
        }
        if (op == 1)
        {
            ++g_testHostQuitCommitCalls;
            g_testHostQuitCommitDrain = g_testGameWorkDrained;
            if (!g_testHostQuitArmed) return 4;
            g_testHostQuitArmed = false;
            if (!g_testHostQuitSignalAvailable) return 5;
            ++g_testHostQuitPushCalls;
            return 0;
        }
        return 6;
    }

    int g_testHostReturnStatus = -1;  // -1 derives from the phase; otherwise the status byte returned
    int g_testHostReturnCalls = 0;
    DWORD g_testHostReturnLastThreadId = 0;
    int g_testHostReturnDelayTicks = 1;

    void ClearTestHostReturnToMenu()
    {
        g_testHostReturnStatus = -1;
        g_testHostReturnCalls = 0;
        g_testHostReturnLastThreadId = 0;
        g_testHostReturnPending = false;
        g_testHostReturnTicks = 0;
        g_testHostReturnDelayTicks = 1;
    }

    unsigned char __cdecl StubReturnToMenu()
    {
        ++g_testHostReturnCalls;
        g_testHostReturnLastThreadId = GetCurrentThreadId();
        if (g_testHostReturnStatus >= 0)
            return static_cast<unsigned char>(g_testHostReturnStatus);
        if (g_testHostGameStatus.phase == 1) return 1;
        if (g_testHostGameStatus.phase == 2) return 2;
        if (g_testHostGameStatus.phase != 3) return 3;
        g_testHostReturnPending = true;
        g_testHostReturnTicks = g_testHostReturnDelayTicks;
        return 0;
    }

    void FillTable(Table* table)
    {
#include "ck2net_test_host_table.g.inc"
    }


    bool LastSegmentIs(const std::wstring& path, const wchar_t* name)
    {
        size_t end = path.find_last_not_of(L"\\/");
        if (end == std::wstring::npos)
            return false;
        size_t slash = path.find_last_of(L"\\/", end);
        std::wstring segment = slash == std::wstring::npos ? path : path.substr(slash + 1, end - slash);
        return _wcsicmp(segment.c_str(), name) == 0;
    }

    int __cdecl StubBaseRead(void* object, int entity, int member, int witness,
                             std::int64_t* outValue)
    {
        ++g_baseReadCalls;
        if (outValue != nullptr)
            *outValue = 0;
        if (object == nullptr)
            return 0; // an empty handle: nothing read
        if (entity != static_cast<int>(ck2net::kEntityCharacter) ||
            member < 0 || member >= static_cast<int>(ck2net::kBaseMemberCount))
            return -1;
        const ck2net::BaseRow& row = ck2net::kBaseRows[member];
        if (row.entity != static_cast<std::uint32_t>(entity) ||
            row.getWitness != static_cast<std::uint32_t>(witness))
            return -1;
        std::int64_t value = 0;
        if (std::strcmp(row.name, "Character.Id") == 0)
            value = StubGetId(object);
        else if (std::strcmp(row.name, "Character.Age") == 0)
            value = 42;
        else if (std::strcmp(row.name, "Character.IsValid") == 0)
            value = 1;
        else
            return -1;
        if (outValue != nullptr)
            *outValue = value;
        return 1;
    }
}

    // Engine stand-ins for the clause harness: the real layout work only, nothing else.
namespace
{
    constexpr size_t kStandInTriggerBase = 0xB8;
    constexpr size_t kStandInEffectBase = 0x60;
    constexpr uint32_t kStandInValueToken = 0xFFFFFFFFu;
    constexpr uint32_t kBaseDtorCanary = 0x0BADC0DEu;

    int g_clauseCtorCalls = 0;
    int g_clauseBaseDtorCalls = 0;
    int g_walkerChildren = 0;
    int g_blockDtorCalls = 0;

    unsigned char __cdecl StandInStub() { return 0; }
    void __cdecl StandInVoidStub(void*) {}

    void FillClauseBase(unsigned char* self, size_t size)
    {
        std::memset(self, 0, size);

        *reinterpret_cast<uint32_t*>(self + 0x08) = 0x18E;
        *reinterpret_cast<uint32_t*>(self + 0x28) = 0;
        self[0x2C] = 0;
        self[0x30] = 0;
        *reinterpret_cast<size_t*>(self + 0x40) = 0;
        *reinterpret_cast<size_t*>(self + 0x48) = 0xF;
        *reinterpret_cast<uint32_t*>(self + 0x50) = 0xFFFFFFFFu;
        *reinterpret_cast<void**>(self + 0x58) = reinterpret_cast<void*>(static_cast<uintptr_t>(-1));
    }

    void FillTriggerValue(unsigned char* self)
    {
        self[0x68] = 0;
        *reinterpret_cast<size_t*>(self + 0x78) = 0;
        *reinterpret_cast<size_t*>(self + 0x80) = 0xF;
        *reinterpret_cast<uint32_t*>(self + 0x88) = kStandInValueToken;
        *reinterpret_cast<uint32_t*>(self + 0x90) = 0;
        *reinterpret_cast<uint32_t*>(self + 0x98) = 0;
        *reinterpret_cast<void**>(self + 0xA0) = reinterpret_cast<void*>(static_cast<uintptr_t>(-1));
        self[0xA8] = static_cast<unsigned char>((self[0xA8] & 0xE0) | 0x20);
        self[0xB0] = 1;
    }

    void __cdecl StandInCtorTrigger(void* object, void*, void*, void*)
    {
        auto* self = static_cast<unsigned char*>(object);
        FillClauseBase(self, kStandInTriggerBase);
        FillTriggerValue(self);
        ++g_clauseCtorCalls;
    }

    void __cdecl StandInCtorEffect(void* object, void*, void*, void*)
    {
        auto* self = static_cast<unsigned char*>(object);
        FillClauseBase(self, kStandInEffectBase);
        ++g_clauseCtorCalls;
    }

    void __cdecl StandInBaseDtor(void* object)
    {
        auto* self = static_cast<unsigned char*>(object);
        auto** begin = reinterpret_cast<void**>(*reinterpret_cast<uintptr_t*>(self + 0x10));
        auto** end = reinterpret_cast<void**>(*reinterpret_cast<uintptr_t*>(self + 0x18));
        for (auto** child = begin; begin != nullptr && child < end; ++child)
        {
            if (*child == nullptr)
                continue;
            auto destroy = reinterpret_cast<void*(__cdecl*)(void*, int)>((*static_cast<void***>(*child))[0]);
            destroy(*child, 1);
        }
        ++g_clauseBaseDtorCalls;
        *reinterpret_cast<uint32_t*>(self + 0x08) = kBaseDtorCanary;
    }

    void __cdecl StandInWalkEffect(void* object, void* context)
    {
        auto* self = static_cast<unsigned char*>(object);
        auto* ctx = static_cast<unsigned char*>(context);
        if (ctx[0xD5] != 0)
            return;

        int saved = *reinterpret_cast<int*>(ctx + 0xD0);
        auto** begin = reinterpret_cast<void**>(*reinterpret_cast<uintptr_t*>(self + 0x10));
        auto** end = reinterpret_cast<void**>(*reinterpret_cast<uintptr_t*>(self + 0x18));
        for (auto** child = begin; begin != nullptr && child < end; ++child)
        {
            auto slot = reinterpret_cast<void(__cdecl*)(void*, void*)>((*static_cast<void***>(*child))[12]);
            slot(*child, context);
            ++g_walkerChildren;
            if (ctx[0xD5] != 0)
                break;
            ++*reinterpret_cast<int*>(ctx + 0xD0);
            *reinterpret_cast<int*>(ctx + 0xC8) = *reinterpret_cast<int*>(ctx + 0xD0);
            *reinterpret_cast<int*>(ctx + 0xCC) = *reinterpret_cast<int*>(ctx + 0xD0);
        }
        *reinterpret_cast<int*>(ctx + 0xD0) = saved;
        *reinterpret_cast<int*>(ctx + 0xC8) = saved;
        *reinterpret_cast<int*>(ctx + 0xCC) = saved;
    }

    void* __cdecl StandInBlockDtor(void* object, int flags)
    {
        auto* self = static_cast<unsigned char*>(object);
        void** begin = *reinterpret_cast<void***>(self + 0x10);
        void** end = *reinterpret_cast<void***>(self + 0x18);
        for (void** child = begin; begin != nullptr && child < end; ++child)
        {
            if (*child == nullptr)
                continue;
            auto destroy = reinterpret_cast<void*(__cdecl*)(void*, int)>((*static_cast<void***>(*child))[0]);
            destroy(*child, 1);
        }
        if (begin != nullptr)
            ::operator delete[](begin);
        ++g_blockDtorCalls;
        if ((flags & 1) != 0)
            ::operator delete(self);
        return object;
    }

    constexpr int kStandInTriggerSlots = 17;
    constexpr int kStandInEffectSlots = 15;
    constexpr int kStandInBlockSlots = 17;

    void* g_standInTriggerVtable[kStandInTriggerSlots];
    void* g_standInEffectVtable[kStandInEffectSlots];
    void* g_standInBlockVtable[kStandInBlockSlots];

    void FillVtable(void** vtable, int count, void* destroy, void* twelve)
    {
        for (int slot = 0; slot < count; ++slot)
            vtable[slot] = reinterpret_cast<void*>(&StandInStub);
        vtable[0] = destroy;
        vtable[12] = twelve;
    }

    Ck2NetClauseEngine g_standInEngine = {};

    void __cdecl StandInLog(int level, const char* text)
    {
        Say("[clause log %d] %s\n", level, text);
    }

    void* __cdecl StandInResolveScope(void* context)
    {
        (void)context;
        return FakeCharacter;
    }

    int __cdecl StandInResolveScopeValue(void* scope, int tokenId, const char* text,
                                         int declaredKind, void** outObject, int* outKind,
                                         unsigned* reportedFlags)
    {
        (void)scope;
        (void)tokenId;
        (void)text;
        (void)declaredKind;
        (void)reportedFlags;
        if (outObject != nullptr)
            *outObject = nullptr;
        if (outKind != nullptr)
            *outKind = 0;
        return 0;
    }

    int __cdecl HarnessParentRun(void* child, void* context)
    {
        const int before = g_walkerChildren;
        auto* block = static_cast<unsigned char*>(::operator new(kStandInEffectBase));
        std::memset(block, 0, kStandInEffectBase);

        void** children = static_cast<void**>(::operator new[](sizeof(void*)));
        children[0] = child;

        *reinterpret_cast<void***>(block) = g_standInBlockVtable;
        *reinterpret_cast<void***>(block + 0x10) = children;
        *reinterpret_cast<void***>(block + 0x18) = children + 1;
        *reinterpret_cast<void***>(block + 0x20) = children + 1;

        Say("[harness] block %p, child %p\n", block, child);
        auto walk = reinterpret_cast<void(__cdecl*)(void*, void*)>(g_standInBlockVtable[12]);
        walk(block, context);

        auto destroy = reinterpret_cast<void*(__cdecl*)(void*, int)>(g_standInBlockVtable[0]);
        destroy(block, 1);
        return g_walkerChildren - before;
    }

    void BuildStandInEngine()
    {
        FillVtable(g_standInTriggerVtable, kStandInTriggerSlots,
                   reinterpret_cast<void*>(&StandInBaseDtor), reinterpret_cast<void*>(&StandInStub));
        FillVtable(g_standInEffectVtable, kStandInEffectSlots,
                   reinterpret_cast<void*>(&StandInBaseDtor), reinterpret_cast<void*>(&StandInStub));
        FillVtable(g_standInBlockVtable, kStandInBlockSlots,
                   reinterpret_cast<void*>(&StandInBlockDtor), reinterpret_cast<void*>(&StandInWalkEffect));

        g_standInEngine.version = CK2NET_CLAUSE_API_VERSION;
        g_standInEngine.triggerVtable = g_standInTriggerVtable;
        g_standInEngine.effectVtable = g_standInEffectVtable;
        g_standInEngine.ctorTrigger = &StandInCtorTrigger;
        g_standInEngine.ctorEffect = &StandInCtorEffect;
        g_standInEngine.dtorValue = &StandInVoidStub;
        g_standInEngine.dtorTriggerBase = &StandInBaseDtor;
        g_standInEngine.dtorEffectBase = &StandInBaseDtor;
        g_standInEngine.resolveScope = &StandInResolveScope;
        g_standInEngine.log = &StandInLog;
        g_standInEngine.resolveScopeValue = &StandInResolveScopeValue;
    }
}

