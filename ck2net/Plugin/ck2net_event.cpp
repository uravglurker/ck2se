#include "ck2net_internal.h"

namespace ck2net_internal {


bool BindEventCounter() {
    g_eventCounter = nullptr;
    if (g_eventCounterOverride != nullptr) {
        g_eventCounter = g_eventCounterOverride;
        return true;
    }

    HMODULE main = GetModuleHandleW(nullptr);
    if (main == nullptr) {
        Log(2, "event id counter: no main module - event registration is disabled");
        return false;
    }
    const std::uintptr_t base = reinterpret_cast<std::uintptr_t>(main);
    if (g_eventManager == nullptr ||
        reinterpret_cast<std::uintptr_t>(g_eventManager) != base + kEventManagerRva) {
        Log(2, "event id counter: the event manager is not at main+0x%llx, so the main "
               "module is not the pinned image - event registration is disabled",
            static_cast<unsigned long long>(kEventManagerRva));
        return false;
    }

    auto* counter = reinterpret_cast<std::int32_t*>(base + kEventCounterRva);
    std::int32_t value = 0;
    __try {
        value = *counter;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        value = 0;
    }
    if (value < kFirstNamespaceBase ||
        (value - kFirstNamespaceBase) % kNamespaceBlock != 0) {
        Log(2, "event id counter at main+0x%llx holds %d, which is not a namespace base - "
               "event registration is disabled",
            static_cast<unsigned long long>(kEventCounterRva), value);
        return false;
    }
    g_eventCounter = counter;
    Log(0, "event id counter: main+0x%llx = %d",
        static_cast<unsigned long long>(kEventCounterRva), value);
    return true;
}

bool BuildEventEngine() {
    g_eventWired = false;
    std::uintptr_t ctor = 0;
    std::uintptr_t vtable = 0;
    std::uintptr_t manager = 0;
    std::uintptr_t lookup = 0;
    std::uintptr_t fire = 0;
    std::uintptr_t namespaceFind = 0;
    std::uintptr_t namespaceInsert = 0;
    std::uintptr_t optionCtor = 0;
    std::uintptr_t optionVtable = 0;
    std::uintptr_t textCtor = 0;
    std::uintptr_t textVtable = 0;
    std::uintptr_t pickerCtor = 0;
    std::uintptr_t pickerVtable = 0;
    std::uintptr_t preTriggerCtor = 0;
    std::uintptr_t preTriggerVtable = 0;
    std::uintptr_t indexBuild = 0;
    std::uintptr_t available = 0;
    std::uintptr_t courtiersMtth = 0;
    std::uintptr_t timeEntryCtor = 0;
    std::uintptr_t timeEntryVtable = 0;

    const bool haveManager = ResolveId(kIdEventManager, "the event manager getter", manager);
    const bool haveCtor = ResolveId(kIdEventCtor, "the event ctor", ctor);
    const bool haveVtable = ResolveId(kIdEventVtable, "the event vtable", vtable);
    const bool haveLookup = ResolveId(kIdEventLookup, "the event id lookup", lookup);
    std::uintptr_t copyOver = 0;
    const bool haveCopyOver =
        ResolveId(kIdEventCopyOver, "the duplicate event take-over", copyOver);
    const bool haveFire = ResolveId(kIdEventFire, "the event fire path", fire);
    std::uintptr_t schedule = 0;
    const bool haveSchedule =
        ResolveId(kIdEventSchedule, "the delayed event queue", schedule);
    const bool haveNamespaceFind =
        ResolveId(kIdEventNamespaceFind, "the event namespace find", namespaceFind);
    const bool haveNamespaceInsert =
        ResolveId(kIdEventNamespaceInsert, "the event namespace insert", namespaceInsert);
    const bool haveOptionCtor = ResolveId(kIdEventOptionCtor, "the event option ctor", optionCtor);
    const bool haveOptionVtable =
        ResolveId(kIdEventOptionVtable, "the event option vtable", optionVtable);
    const bool haveTextCtor = ResolveId(kIdEventTextCtor, "the option text ctor", textCtor);
    const bool haveTextVtable = ResolveId(kIdEventTextVtable, "the option text vtable", textVtable);
    const bool havePickerCtor =
        ResolveId(kIdEventPickerCtor, "the title/description picker ctor", pickerCtor);
    const bool havePickerVtable =
        ResolveId(kIdEventPickerVtable, "the title/description picker vtable", pickerVtable);
    const bool havePreTriggerCtor =
        ResolveId(kIdEventPreTriggerCtor, "the event pre-trigger ctor", preTriggerCtor);
    const bool havePreTriggerVtable =
        ResolveId(kIdEventPreTriggerVtable, "the event pre-trigger vtable", preTriggerVtable);
    const bool haveIndexBuild =
        ResolveId(kIdEventIndexBuild, "the event pulse/MTTH index builder", indexBuild);
    const bool haveAvailable =
        ResolveId(kIdEventAvailable, "the event availability gate", available);
    const bool haveCourtiersMtth =
        ResolveId(kIdCourtiersMtthEvents, "COURTIERS_MTTTH_EVENTS", courtiersMtth);
    const bool haveTimeEntryCtor =
        ResolveId(kIdEventTimeEntryCtor, "the MTTH modifier entry ctor", timeEntryCtor);
    const bool haveTimeEntryVtable =
        ResolveId(kIdEventTimeEntryVtable, "the MTTH modifier entry vtable", timeEntryVtable);

    if (!haveManager || !haveCtor || !haveVtable || !haveLookup || !haveFire ||
        !haveNamespaceFind || !haveNamespaceInsert || !haveOptionCtor || !haveOptionVtable ||
        !haveTextCtor || !haveTextVtable || !havePickerCtor || !havePickerVtable) {
        Log(2, "event registration is disabled in this load: an address an event rests on did "
               "not resolve above, so nothing is built");
        return false;
    }

    g_eventCtor = reinterpret_cast<EventCtorFn>(ctor);
    g_eventVtable = reinterpret_cast<void*>(vtable);
    g_eventManager = reinterpret_cast<EventManagerFn>(manager);
    g_eventLookup = reinterpret_cast<EventLookupFn>(lookup);
    g_eventCopyOver = haveCopyOver ? reinterpret_cast<EventCopyOverFn>(copyOver) : nullptr;
    g_eventFire = reinterpret_cast<EventFireFn>(fire);
    g_eventSchedule = haveSchedule ? reinterpret_cast<EventScheduleFn>(schedule) : nullptr;
    if (!haveSchedule) {
        Log(1, "the delayed event queue did not resolve: FireEvent(name, days, random) is "
               "refused in this load, an immediate fire still works");
    }
    g_eventNamespaceFind = reinterpret_cast<EventNamespaceFindFn>(namespaceFind);
    g_eventNamespaceInsert = reinterpret_cast<EventNamespaceInsertFn>(namespaceInsert);
    g_eventOptionCtor = reinterpret_cast<EventOptionCtorFn>(optionCtor);
    g_eventOptionVtable = reinterpret_cast<void*>(optionVtable);
    g_eventTextCtor = reinterpret_cast<EventTextCtorFn>(textCtor);
    g_eventTextVtable = reinterpret_cast<void*>(textVtable);
    g_eventPickerCtor = reinterpret_cast<EventPickerCtorFn>(pickerCtor);
    g_eventPickerVtable = reinterpret_cast<void*>(pickerVtable);
    g_eventAvailable = haveAvailable ? reinterpret_cast<EventAvailableFn>(available) : nullptr;
    if (!haveAvailable) {
        Log(1, "event availability gate unavailable: the MTTH insert path is disabled in "
               "this load, explicit fire still works");
    }
    g_courtiersMtthEvents =
        haveCourtiersMtth ? reinterpret_cast<const std::uint8_t*>(courtiersMtth) : nullptr;
    if (!haveCourtiersMtth) {
        Log(1, "COURTIERS_MTTTH_EVENTS did not resolve: mean_time_to_happen is refused in "
               "this load, explicit fire still works");
    }
    if (havePreTriggerCtor && havePreTriggerVtable) {
        g_eventPreTriggerCtor = reinterpret_cast<EventPreTriggerCtorFn>(preTriggerCtor);
        g_eventPreTriggerVtable = reinterpret_cast<void*>(preTriggerVtable);
    } else {
        g_eventPreTriggerCtor = nullptr;
        g_eventPreTriggerVtable = nullptr;
        Log(1, "event trigger slot unavailable: the pre-trigger block class did not resolve - "
               "an event that declares Trigger is refused");
    }
    if (haveIndexBuild) {
        g_eventIndexBuild = reinterpret_cast<EventIndexBuildFn>(indexBuild);
        Log(0, "event index builder resolved: 0x%llx",
            static_cast<unsigned long long>(indexBuild));
    } else {
        g_eventIndexBuild = nullptr;
        Log(1, "event index builder unavailable: mean_time_to_happen is refused in this load, "
               "explicit fire still works");
    }
    if (haveTimeEntryCtor && haveTimeEntryVtable) {
        g_eventTimeEntryCtor = reinterpret_cast<EventTimeEntryCtorFn>(timeEntryCtor);
        g_eventTimeEntryVtable = reinterpret_cast<void*>(timeEntryVtable);
        Log(0, "MTTH modifier entry ready: ctor 0x%llx, vtable 0x%llx",
            static_cast<unsigned long long>(timeEntryCtor),
            static_cast<unsigned long long>(timeEntryVtable));
    } else {
        g_eventTimeEntryCtor = nullptr;
        g_eventTimeEntryVtable = nullptr;
        Log(1, "MTTH modifier entry unavailable: mean_time_to_happen.modifier is refused in "
               "this load, the base block still works");
    }
    g_eventWired = true;
    if (!BindEventCounter()) {
        g_eventWired = false;
        return false;
    }
    Log(0, "event engine ready: ctor 0x%llx, vtable 0x%llx, lookup 0x%llx, fire 0x%llx, "
           "schedule 0x%llx, %zu byte object",
        static_cast<unsigned long long>(ctor), static_cast<unsigned long long>(vtable),
        static_cast<unsigned long long>(lookup), static_cast<unsigned long long>(fire),
        static_cast<unsigned long long>(schedule), kEventSize);
    return true;
}

void* EventManager() {
    if (!g_eventWired || g_eventManager == nullptr) return nullptr;
    return g_eventManager(nullptr, nullptr, nullptr, nullptr);
}

EventBlock* FindEventBlock(const char* modId) {
    for (EventBlock& block : g_eventBlocks) {
        if (std::strcmp(block.modId, modId) == 0) return &block;
    }
    return nullptr;
}

EventRecord* FindEvent(const char* name) {
    for (EventRecord& event : g_events) {
        if (std::strcmp(event.name, name) == 0) return &event;
    }
    return nullptr;
}

void DestroyEventObject(void* object) {
    if (object == nullptr) return;
    void** vtable = *static_cast<void***>(object);
    auto destroy = reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[0]);
    destroy(object, 1);
}

// The event and option destructors release their vectors but never their elements, so teardown does it here.
void DestroyEventEntry(void* entry) {
    if (entry == nullptr) return;
    void** vtable = *static_cast<void***>(entry);
    auto destroy = reinterpret_cast<void* (__cdecl*)(void*, int)>(vtable[0]);
    destroy(entry, 1);
}

// The base is the engine's namespace counter, advanced exactly as the parser's `namespace =` handler does (0x1406CC5B0#L441, #L459).
// No object with a destructor may be live in a function that touches the counter through __try.
bool ReadEventCounter(std::int32_t& out) {
    out = 0;
    if (g_eventCounter == nullptr) return false;
    __try {
        out = *g_eventCounter;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

bool AdvanceEventCounter(std::int32_t base) {
    if (g_eventCounter == nullptr) return false;
    __try {
        *g_eventCounter = base + kNamespaceBlock;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    return true;
}

// shareExisting: true is the preserved-id path (a shared base is the point); false refuses a name the parse owns.
bool TakeEventRange(const char* name, bool shareExisting, std::int32_t* outBase, bool* shared) {
    *outBase = 0;
    if (shared != nullptr) *shared = false;

    void* manager = EventManager();
    if (manager == nullptr) {
        Log(2, "event namespace '%s': the event manager is unavailable - no block taken", name);
        return false;
    }
    if (g_pushBack == nullptr) {
        Log(2, "event namespace '%s': the children push_back is not resolved - no block taken",
            name);
        return false;
    }

    std::string text(name);
    void* existing = g_eventNamespaceFind(manager, &text);
    if (existing != nullptr) {
        if (!shareExisting) {
            Log(2, "event namespace '%s' is already in the namespace table - the host will not "
                   "share it, so this mod registers no event; rename the mod or remove the "
                   "namespace declaration (a host entry left by an earlier failed attempt reads "
                   "the same way)",
                name);
            return false;
        }
        const std::int32_t existingBase =
            *reinterpret_cast<const std::int32_t*>(static_cast<unsigned char*>(existing) +
                                                   kNamespaceBaseOffset);
        if (existingBase < kFirstNamespaceBase ||
            (existingBase - kFirstNamespaceBase) % kNamespaceBlock != 0) {
            Log(2, "event namespace '%s': the entry in the namespace table holds %d, which is "
                   "not a namespace base - no range taken",
                name, existingBase);
            return false;
        }
        *outBase = existingBase;
        if (shared != nullptr) *shared = true;
        return true;
    }

// Anything but a namespace base would number this block outside the ranges the formatter and the walk agree on.
    std::int32_t base = 0;
    if (!ReadEventCounter(base)) {
        Log(2, "event namespace '%s': the namespace counter (main+0x%llx) cannot be read - no "
               "block taken",
            name, static_cast<unsigned long long>(kEventCounterRva));
        return false;
    }
    if (base < kFirstNamespaceBase || (base - kFirstNamespaceBase) % kNamespaceBlock != 0) {
        Log(2, "event namespace '%s': the namespace counter holds %d, which is not a namespace "
               "base - no block taken",
            name, base);
        return false;
    }

// 0x1406CF060 walks the vector in order: the new base must sit at or above every namespace already numbered.
    auto* vector = static_cast<unsigned char*>(manager) + kEventManagerNamespaceVectorOffset;
    auto** begin = *reinterpret_cast<void***>(vector);
    auto** end = *reinterpret_cast<void***>(vector + 8);
    for (auto** entry = begin; begin != nullptr && entry < end; ++entry) {
        if (*entry == nullptr) continue;
        const std::int32_t entryBase =
            *reinterpret_cast<const std::int32_t*>(static_cast<unsigned char*>(*entry) +
                                                   kNamespaceBaseOffset);
        if (base < entryBase + kNamespaceBlock) {
            Log(2, "event namespace '%s': base %d would not append above the namespace at %d - "
                   "no block taken",
                name, base, entryBase);
            return false;
        }
    }

    void* memory = g_decisionAlloc(kNamespaceSize);
    if (memory == nullptr) {
        Log(2, "event namespace '%s': no memory for the %zu byte entry - no block taken", name,
            kNamespaceSize);
        return false;
    }
    std::memset(memory, 0, kNamespaceSize);
    auto* bytes = static_cast<unsigned char*>(memory);
    *reinterpret_cast<std::size_t*>(bytes + 0x18) = 0xF;  // an empty SSO std::string
    g_assign(bytes, name, std::strlen(name));

// The parser's order: map insert, vector push, base write, counter step last.
    g_eventNamespaceInsert(manager, memory);
    g_pushBack(vector, &memory);
    if (!VectorHas(vector, memory)) {
        Log(2, "event namespace '%s': the entry was not appended to the manager vector - no "
               "block taken",
            name);
        return false;
    }
    *reinterpret_cast<std::int32_t*>(bytes + kNamespaceBaseOffset) = base;

    if (!AdvanceEventCounter(base)) {
        Log(2, "event namespace '%s': the entry is in the vector at base %d but the namespace "
               "counter could not be advanced - no block taken",
            name, base);
        return false;
    }

    *outBase = base;
    return true;
}

bool EnsureEventBlock(const char* modId) {
    if (FindEventBlock(modId) != nullptr) return true;
    if (modId == nullptr || modId[0] == '\0') return false;
    NoteContentDeclared(modId, "event_blocks", modId);

    try {
        g_eventBlocks.reserve(g_eventBlocks.size() + 1);
    } catch (...) {
        Log(2, "event namespace '%s': the block table could not grow past %zu entries - no block "
               "taken",
            modId, g_eventBlocks.size());
        return false;
    }

    std::int32_t base = 0;
    if (!TakeEventRange(modId, false, &base, nullptr)) return false;

    g_eventBlocks.emplace_back();
    EventBlock& block = g_eventBlocks.back();
    std::snprintf(block.modId, sizeof(block.modId), "%s", modId);
    block.base = base;
    block.next = base;
    Log(0, "event id range for namespace '%s': base %d, %d ids from the namespace counter, "
           "which is now %d",
        modId, base, kNamespaceBlock, base + kNamespaceBlock);
    NoteContentApplied(modId, "event_blocks", modId, base);
    return true;
}

void* MakeEventPicker(const char* key) {
    void* memory = g_decisionAlloc(kPickerSize);
    if (memory == nullptr) {
        Log(2, "event text picker: no memory for the %zu byte entry", kPickerSize);
        return nullptr;
    }
    std::string text(key);
    void* entry = g_eventPickerCtor(memory, &text);
    if (entry == nullptr || *static_cast<void**>(entry) != g_eventPickerVtable) {
        Log(2, "event text picker: ctor %p returned %p (vtable %p, expected %p)", g_eventPickerCtor,
            entry, entry != nullptr ? *static_cast<void**>(entry) : nullptr,
            g_eventPickerVtable);
        g_decisionFree(memory);
        return nullptr;
    }
    return entry;
}

// The key goes through the engine's assign: a direct field write would replace a pointer the engine frees.
void* MakeEventTextEntry(const char* key) {
    void* memory = g_decisionAlloc(kTextEntrySize);
    if (memory == nullptr) return nullptr;
    void* entry = g_eventTextCtor(memory, nullptr, nullptr, nullptr);
    if (entry == nullptr || *static_cast<void**>(entry) != g_eventTextVtable) {
        g_decisionFree(memory);
        return nullptr;
    }
    g_assign(static_cast<unsigned char*>(entry) + kTextEntryKeyOffset, key, std::strlen(key));
    return entry;
}

void* MakeEventTriggerClause(const char* name, void* body, void* state) {
    if (body == nullptr) return nullptr;
    unsigned char token[ck2net::kTokenRecordSize] = {};
    const std::int32_t unknownKind = ck2net::kUnknownWordKind;
    std::memcpy(token, &unknownKind, sizeof(unknownKind));
    std::snprintf(reinterpret_cast<char*>(token) + sizeof(unknownKind),
                  ck2net::kTokenRecordSize - sizeof(unknownKind), "%s", name);
    return MakeDecisionClause(name, CK2NET_CLAUSE_TRIGGER, body, state, token);
}

void* MakeEventTriggerBlock(const char* name, void* body, void* state, void** clauseOut) {
    *clauseOut = nullptr;
    if (body == nullptr) return nullptr;
    if (g_eventPreTriggerCtor == nullptr || g_eventPreTriggerVtable == nullptr) return nullptr;

    void* memory = g_decisionAlloc(kEventTriggerBlockSize);
    if (memory == nullptr) return nullptr;
    void* block = g_eventPreTriggerCtor(memory);
    if (block == nullptr || *static_cast<void**>(block) != g_eventPreTriggerVtable) {
        g_decisionFree(memory);
        return nullptr;
    }

    void* clause = MakeEventTriggerClause(name, body, state);
    if (clause == nullptr) {
        DestroyDecisionClause(block);
        return nullptr;
    }
    void* value = clause;
    g_pushBack(static_cast<unsigned char*>(block) + kBlockChildrenOffset, &value);
    if (!VectorHas(static_cast<unsigned char*>(block) + kBlockChildrenOffset, clause)) {
        DestroyDecisionClause(clause);
        DestroyDecisionClause(block);
        return nullptr;
    }
    *clauseOut = clause;
    return block;
}

void* MakeEventOption(const EventOptionSpec& spec, const char* eventName, void** textOut,
                      void** effectOut, void** triggerOut) {
    *textOut = nullptr;
    *effectOut = nullptr;
    *triggerOut = nullptr;

    void* memory = g_decisionAlloc(kOptionSize);
    if (memory == nullptr) {
        Log(2, "event '%s' (mod '%s'): no memory for the %zu byte option", eventName,
            g_currentMod, kOptionSize);
        return nullptr;
    }
    void* option = g_eventOptionCtor(memory, nullptr, nullptr, nullptr);
    if (option == nullptr || *static_cast<void**>(option) != g_eventOptionVtable) {
        g_decisionFree(memory);
        Log(2, "event '%s' (mod '%s'): the option ctor did not produce the resolved vtable",
            eventName, g_currentMod);
        return nullptr;
    }

    void* text = MakeEventTextEntry(spec.text);
    if (text == nullptr) {
        DestroyEventObject(option);
        Log(2, "event '%s' (mod '%s'): the option text entry could not be built", eventName,
            g_currentMod);
        return nullptr;
    }
    void* textValue = text;
    g_pushBack(static_cast<unsigned char*>(option) + kOptionTextVectorOffset, &textValue);
    if (!VectorHas(static_cast<unsigned char*>(option) + kOptionTextVectorOffset, text)) {
        DestroyEventEntry(text);
        DestroyEventObject(option);
        Log(2, "event '%s' (mod '%s'): the option text entry was not appended", eventName,
            g_currentMod);
        return nullptr;
    }

    void* effect = nullptr;
    if (spec.body != nullptr) {
        Ck2NetClauseInit init{};
        init.shape = CK2NET_CLAUSE_EFFECT;
        init.body = spec.body;
        init.state = spec.state;
        init.releaseState = &ReleaseManagedState;
        init.value = nullptr;
        init.modId = g_currentMod;
        init.key = eventName;
        init.ctorArgs[0] = nullptr;
        init.ctorArgs[1] = nullptr;
        init.ctorArgs[2] = nullptr;
        effect = g_clause->create(&init, &g_engine);
        if (effect == nullptr) {
            DestroyEventEntry(text);
            DestroyEventObject(option);
            Log(2, "event '%s' (mod '%s'): the option effect clause could not be built",
                eventName, g_currentMod);
            return nullptr;
        }
        void* effectValue = effect;
        g_pushBack(static_cast<unsigned char*>(option) + kOptionEffectOffset + kBlockChildrenOffset,
                   &effectValue);
        if (!VectorHas(static_cast<unsigned char*>(option) + kOptionEffectOffset +
                           kBlockChildrenOffset,
                       effect)) {
            DestroyEventEntry(effect);
            DestroyEventEntry(text);
            DestroyEventObject(option);
            Log(2, "event '%s' (mod '%s'): the option effect was not appended", eventName,
                g_currentMod);
            return nullptr;
        }
    }

    void* trigger = nullptr;
    if (spec.triggerBody != nullptr) {
        void* block = *reinterpret_cast<void**>(static_cast<unsigned char*>(option) +
                                                 kOptionTriggerOffset);
// Null is refused explicitly: two nulls would compare equal and let an ungated option through.
        if (block == nullptr || g_eventPreTriggerVtable == nullptr ||
            block != g_eventPreTriggerVtable) {
            DestroyEventEntry(text);
            DestroyEventObject(option);
            Log(2, "event '%s' (mod '%s'): the option trigger block is %p, not the resolved "
                   "class %p - nothing registered",
                eventName, g_currentMod, block, g_eventPreTriggerVtable);
            return nullptr;
        }
        trigger = MakeEventTriggerClause(eventName, spec.triggerBody, spec.triggerState);
        if (trigger == nullptr) {
            DestroyEventEntry(text);
            DestroyEventObject(option);
            Log(2, "event '%s' (mod '%s'): the option trigger clause could not be built",
                eventName, g_currentMod);
            return nullptr;
        }
        void* triggerValue = trigger;
        g_pushBack(static_cast<unsigned char*>(option) + kOptionTriggerOffset +
                       kBlockChildrenOffset,
                   &triggerValue);
        if (!VectorHas(static_cast<unsigned char*>(option) + kOptionTriggerOffset +
                           kBlockChildrenOffset,
                       trigger)) {
            DestroyDecisionClause(trigger);
            DestroyEventEntry(text);
            DestroyEventObject(option);
            Log(2, "event '%s' (mod '%s'): the option trigger was not appended", eventName,
                g_currentMod);
            return nullptr;
        }
    }

    *textOut = text;
    *effectOut = effect;
    *triggerOut = trigger;
    return option;
}

bool ValidateEventRequest(const char* name, const char*& modId, const char* title,
                          const char* desc, void* triggerBody, void* triggerState,
                          int hideWindow, const EventOptionSpec* options, int optionCount,
                          bool allowExistingName) {
    modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (!g_eventWired) {
        Log(2, "event '%s' (mod '%s') registered, but the event engine is not wired in this "
               "load - nothing built",
            name != nullptr ? name : "?", modId);
        return false;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "an event was registered without a name - refused");
        return false;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "event '%s' registered outside a mod's Configure - refused", name);
        return false;
    }

    const char* problem = ck2net::EventNameProblem(name);
    if (problem != nullptr) {
        Log(2, "event '%s' (mod '%s') is not a usable name: '%s' %s", name, modId, name, problem);
        return false;
    }
    if (!allowExistingName && FindEvent(name) != nullptr) {
        const EventRecord* existing = FindEvent(name);
        Log(2, "event '%s' is already defined (mod '%s') - the second definition (mod '%s') is "
               "refused",
            name, existing != nullptr ? existing->source : "?", modId);
        return false;
    }
    // A title is optional: the engine's window builder copies an empty title and collapses the
    // Title element when event+0x120 holds no entry (0x1406EAA00#L1429-L1437, #L1569-L1575).
    // A description is required only when the window opens. An empty desc vector at +0x108 makes
    // the picker lookup return null (0x1406C6E60#L28-L29); the builder then leaves the text empty
    // (0x1406EAA00#L1447-L1456) and still writes the Description element with it
    // (#L1578-L1586), so a windowless event may carry no desc - 1,917 of the vanilla character
    // events that declare none are hide_window = yes.
    if (hideWindow == 0 && (desc == nullptr || desc[0] == '\0')) {
        Log(2, "event '%s' (mod '%s') opens a window and needs a description key - refused", name,
            modId);
        return false;
    }
    if (optionCount < 0 || (optionCount > 0 && options == nullptr)) {
        Log(2, "event '%s' (mod '%s') has an option count this request cannot describe (%d) - "
               "refused",
            name, modId, optionCount);
        return false;
    }
    // No option is legal when the window never opens. The parser leaves event+0x150 empty and its
    // loader only warns about a *visible* event with none (0x1406CC5B0#L661-L680,
    // 0x1406C9D50#L53-L66), and the fire path runs the immediate before it walks that vector
    // (0x1406CE130#L153-L166), so a hidden event with none simply fires and returns. A visible one
    // is refused here by policy: the game does not refuse it, it opens the window and builds its
    // rows from the same empty vector (0x1406EAA00#L1627-L1674), leaving nothing to click.
    if (optionCount < 1 && hideWindow == 0) {
        Log(2, "event '%s' (mod '%s') opens a window with no options - the player could not close "
               "it, so this host refuses it (the game does not) - refused",
            name, modId);
        return false;
    }
    if (static_cast<std::size_t>(optionCount) > kMaxEventOptions) {
        Log(2, "event '%s' (mod '%s') has %d options and this build holds %zu - refused", name,
            modId, optionCount, kMaxEventOptions);
        return false;
    }
    for (int index = 0; index < optionCount; ++index) {
        const EventOptionSpec& option = options[index];
        if (option.text == nullptr || option.text[0] == '\0') {
            Log(2, "event '%s' (mod '%s') option %d has no text key - refused", name, modId,
                index + 1);
            return false;
        }
        if (option.body != nullptr && option.state == nullptr) {
            Log(2, "event '%s' (mod '%s') option %d has a body and no state - refused", name,
                modId, index + 1);
            return false;
        }
        if (option.triggerBody != nullptr && option.triggerState == nullptr) {
            Log(2, "event '%s' (mod '%s') option %d has a trigger and no state - refused", name,
                modId, index + 1);
            return false;
        }
    }
    if (triggerBody != nullptr && triggerState == nullptr) {
        Log(2, "event '%s' (mod '%s') has a trigger body and no state - refused", name, modId);
        return false;
    }
    if (triggerBody != nullptr &&
        (g_eventPreTriggerCtor == nullptr || g_eventPreTriggerVtable == nullptr)) {
        Log(2, "event '%s' (mod '%s') asks for a trigger, but the pre-trigger block class did "
               "not resolve in this load - refused",
            name, modId);
        return false;
    }
    if (g_pushBack == nullptr) {
        Log(2, "event '%s' (mod '%s') needs the children push_back and it is not resolved - "
               "nothing built",
            name, modId);
        return false;
    }
    return true;
}

unsigned char RegisterEventBuild(const char* name, const char* modId, std::int32_t id,
                                 const char* title, const char* desc, void* triggerBody,
                                 void* triggerState, int hideWindow,
                                 const EventOptionSpec* options, int optionCount,
                                 const char* idLabel, bool place) {
    try {
        g_events.reserve(g_events.size() + 1);
    } catch (...) {
        Log(2, "event '%s' (mod '%s'): no memory for the host table (%zu entries) - nothing "
               "registered",
            name, modId, g_events.size());
        return 0;
    }
    void* memory = g_decisionAlloc(kEventSize);
    if (memory == nullptr) {
        Log(2, "event '%s' (mod '%s'): no memory for the %zu byte object - nothing registered",
            name, modId, kEventSize);
        return 0;
    }
    void* object = g_eventCtor(memory);
    if (object == nullptr || *static_cast<void**>(object) != g_eventVtable) {
        Log(2, "event '%s' (mod '%s'): the ctor did not produce the resolved vtable (got %p, "
               "expected %p) - nothing registered",
            name, modId, object != nullptr ? *static_cast<void**>(object) : nullptr,
            g_eventVtable);
        g_decisionFree(memory);
        return 0;
    }

    auto* bytes = static_cast<unsigned char*>(object);

    const std::uint32_t ctorDlcWordA =
        *reinterpret_cast<std::uint32_t*>(bytes + kEventDlcWordAOffset);
    const std::uint32_t ctorDlcWordB =
        *reinterpret_cast<std::uint32_t*>(bytes + kEventDlcWordBOffset);

    void* triggerBlock = nullptr;
    void* triggerClause = nullptr;
    if (triggerBody != nullptr) {
        triggerBlock = MakeEventTriggerBlock(name, triggerBody, triggerState, &triggerClause);
        if (triggerBlock == nullptr) {
            Log(2, "event '%s' (mod '%s'): the trigger block could not be built - nothing "
                   "registered",
                name, modId);
            DestroyEventObject(object);
            return 0;
        }
        *reinterpret_cast<void**>(bytes + kEventTriggerOffset) = triggerBlock;
    }

    // A title-less event leaves event+0x120 empty, which is what the parser leaves and what the
    // window builder reads as "no Title element" (0x1406EAA00#L1429-L1437, #L1569-L1575).
    void* titleEntry = nullptr;
    if (title != nullptr && title[0] != '\0') {
        titleEntry = MakeEventPicker(title);
        if (titleEntry == nullptr) {
            Log(2, "event '%s' (mod '%s'): the title picker could not be built - nothing "
                   "registered",
                name, modId);
            DestroyEventObject(object);
            return 0;
        }
    }
    // No desc leaves event+0x108 empty, which is what the parser leaves for a windowless event
    // that declares none, and what the window builder reads as an empty description
    // (0x1406C6E60#L28-L29, 0x1406EAA00#L1447-L1456).
    void* descEntry = nullptr;
    if (desc != nullptr && desc[0] != '\0') {
        descEntry = MakeEventPicker(desc);
        if (descEntry == nullptr) {
            Log(2, "event '%s' (mod '%s'): the description picker could not be built - nothing "
                   "registered",
                name, modId);
            DestroyEventEntry(titleEntry);
            DestroyEventObject(object);
            return 0;
        }
        void* descValue = descEntry;
        g_pushBack(bytes + kEventDescVectorOffset, &descValue);
    }
    if (titleEntry != nullptr) {
        void* titleValue = titleEntry;
        g_pushBack(bytes + kEventTitleVectorOffset, &titleValue);
    }
    if ((descEntry != nullptr && !VectorHas(bytes + kEventDescVectorOffset, descEntry)) ||
        (titleEntry != nullptr && !VectorHas(bytes + kEventTitleVectorOffset, titleEntry))) {
        Log(2, "event '%s' (mod '%s'): the text pickers were not appended - nothing registered",
            name, modId);
        DestroyEventEntry(titleEntry);
        DestroyEventEntry(descEntry);
        DestroyEventObject(object);
        return 0;
    }

    EventRecord record{};
    std::snprintf(record.name, sizeof(record.name), "%s", name);
    std::snprintf(record.source, sizeof(record.source), "%s", g_currentMod);
    record.id = id;
    record.object = object;
    record.title = titleEntry;
    record.desc = descEntry;
    record.trigger = triggerBlock;
    record.optionCount = static_cast<std::size_t>(optionCount);

    for (int index = 0; index < optionCount; ++index) {
        void* text = nullptr;
        void* effect = nullptr;
        void* optionTrigger = nullptr;
        void* option = MakeEventOption(options[index], name, &text, &effect, &optionTrigger);
        if (option == nullptr) {
            Log(2, "event '%s' (mod '%s'): option %d could not be built - nothing registered",
                name, modId, index + 1);
            for (std::size_t built = 0; built < record.optionCount; ++built) {
                DestroyEventEntry(record.optionText[built]);
            }
// The option dtor frees only the entries' array, not the entries: destroy them here.
            DestroyEventEntry(record.title);
            DestroyEventEntry(record.desc);
            DestroyEventObject(object);
            return 0;
        }
        void* optionValue = option;
        g_pushBack(bytes + kEventOptionVectorOffset, &optionValue);
        if (!VectorHas(bytes + kEventOptionVectorOffset, option)) {
            DestroyEventEntry(text);
            DestroyEventObject(option);
            for (std::size_t built = 0; built < record.optionCount; ++built) {
                DestroyEventEntry(record.optionText[built]);
            }
            DestroyEventEntry(record.title);
            DestroyEventEntry(record.desc);
            DestroyEventObject(object);
            Log(2, "event '%s' (mod '%s'): option %d was not appended - nothing registered",
                name, modId, index + 1);
            return 0;
        }
        record.options[index] = option;
        record.optionText[index] = text;
        record.optionEffect[index] = effect;
        record.optionTrigger[index] = optionTrigger;
    }

    *reinterpret_cast<std::int32_t*>(bytes + kEventKindOffset) = kEventKindCharacter;
    if (hideWindow != 0)
        bytes[kEventHideWindowOffset] |= 0x80;   // hide_window = yes: no window
    else
        bytes[kEventHideWindowOffset] &= 0x7F;   // hide_window = no: the window opens
    bytes[kEventTriggeredOnlyOffset] |= 0x01;   // is_triggered_only
    bytes[kEventTriggeredFromCodeOffset] |= 0x04;  // triggered_from_code: no validator line

    if (*reinterpret_cast<std::uint32_t*>(bytes + kEventDlcWordAOffset) != ctorDlcWordA ||
        *reinterpret_cast<std::uint32_t*>(bytes + kEventDlcWordBOffset) != ctorDlcWordB) {
        Log(2, "event '%s' (mod '%s'): the fill changed the ctor's DLC words at +0x2B8/+0x2BC "
               "(0x%08X/0x%08X, ctor wrote 0x%08X/0x%08X) - nothing registered",
            name, modId, *reinterpret_cast<std::uint32_t*>(bytes + kEventDlcWordAOffset),
            *reinterpret_cast<std::uint32_t*>(bytes + kEventDlcWordBOffset), ctorDlcWordA,
            ctorDlcWordB);
        for (std::size_t built = 0; built < record.optionCount; ++built) {
            DestroyEventEntry(record.optionText[built]);
        }
        DestroyEventEntry(record.title);
        DestroyEventEntry(record.desc);
        DestroyEventObject(object);
        return 0;
    }

    struct IdPair {
        std::int32_t type;
        std::int32_t id;
    } pair{kEventType, id};
// place=false builds without joining the id map or the manager vector: the take-over copies onto the survivor.
    if (!place) {
        *reinterpret_cast<IdPair*>(bytes + kEventTypeOffset) = pair;
    } else {
    void** vtable = *static_cast<void***>(object);
    using RegisterIdFn = void* (__cdecl*)(void*, IdPair*, int);
    reinterpret_cast<RegisterIdFn>(vtable[6])(object, &pair, 0);
    if (*reinterpret_cast<std::int32_t*>(bytes + kEventTypeOffset) != kEventType ||
        *reinterpret_cast<std::int32_t*>(bytes + kEventIdOffset) != id) {
        Log(2, "event '%s' (mod '%s'): the engine's id registration refused id %d - nothing "
               "registered",
            name, modId, id);
        for (std::size_t built = 0; built < record.optionCount; ++built) {
            DestroyEventEntry(record.optionText[built]);
        }
        DestroyEventEntry(record.title);
        DestroyEventEntry(record.desc);
        DestroyEventObject(object);
        return 0;
    }

    void* manager = EventManager();
    void* value = object;
    g_pushBack(static_cast<unsigned char*>(manager) + kEventManagerVectorOffset, &value);
    if (!VectorHas(static_cast<unsigned char*>(manager) + kEventManagerVectorOffset, object)) {
        Log(1, "event '%s' (mod '%s') registered its id %d but is not in the manager vector - "
               "it will still fire explicitly, but pulse selection will not see it",
            name, modId, id);
    }
    }

    NoteContentApplied(modId, "events", name, id);
    g_events.push_back(record);

    if (!place) {
        Log(0, "built event '%s' (mod '%s') for a take-over at %s: id %d, object %p, %zu "
               "option(s) - not placed",
            name, modId, idLabel != nullptr ? idLabel : "?", id, object, record.optionCount);
    } else if (idLabel != nullptr) {
        Log(0, "registered event '%s' (mod '%s') at %s: id %d, object %p, %zu option(s)", name,
            modId, idLabel, id, object, record.optionCount);
    } else {
        Log(0, "registered event '%s' (mod '%s'): id %d, object %p, %zu option(s)", name, modId,
            id, object, record.optionCount);
    }
    return 1;
}

unsigned char __cdecl TableRegisterEvent(const char* name, const char* title, const char* desc,
                                         void* triggerBody, void* triggerState, int hideWindow,
                                         const EventOptionSpec* options, int optionCount) {
    NoteContentDeclared(g_currentMod, "events", name);
    const char* modId = nullptr;
    if (!ValidateEventRequest(name, modId, title, desc, triggerBody, triggerState, hideWindow,
                              options, optionCount))
        return 0;

    if (!EnsureEventBlock(g_currentMod)) return 0;

    EventBlock* block = FindEventBlock(g_currentMod);
    if (block == nullptr) {
        Log(2, "event '%s' (mod '%s'): the id block is unavailable - nothing built", name, modId);
        return 0;
    }
// The next id is the first no event of this API holds: a preserved range can be the block the mod id names.
    std::int32_t id = block->next;
    while (id < block->base + kIdBlockSize && FindEventById(id) != nullptr) ++id;
    if (id >= block->base + kIdBlockSize) {
        Log(2, "event '%s' (mod '%s') refused: the id block for namespace '%s' is exhausted "
               "(%d ids from %d used)",
            name, modId, g_currentMod, kIdBlockSize, block->base);
        return 0;
    }

    const unsigned char registered =
        RegisterEventBuild(name, modId, id, title, desc, triggerBody, triggerState, hideWindow,
                           options, optionCount, nullptr);
    if (registered != 0) block->next = id + 1;
    return registered;
}

}  // namespace ck2net_internal
