#include "ck2net_internal.h"

namespace ck2net_internal {


IdNamespace* FindIdNamespace(const char* name) {
    if (name == nullptr) return nullptr;
    for (IdNamespace& range : g_idNamespaces) {
        if (std::strcmp(range.name, name) == 0) return &range;
    }
    return nullptr;
}

EventRecord* FindEventById(std::int32_t id) {
    for (EventRecord& event : g_events) {
        if (event.id == id) return &event;
    }
    return nullptr;
}

int __cdecl TableRegisterEventNamespace(const char* name) {
    if (name == nullptr || name[0] == '\0') {
        Log(2, "an event namespace was registered without a name - refused");
        return -1;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "event namespace '%s' registered outside a mod's Configure - refused", name);
        return -1;
    }
    NoteContentDeclared(g_currentMod, "namespaces", name);
    const char* problem = ck2net::KeyTextProblem(name);
    if (problem != nullptr) {
        Log(2, "event namespace '%s' (mod '%s') is not a usable name: '%s' %s", name,
            g_currentMod, name, problem);
        return -1;
    }
    if (std::strchr(name, '.') != nullptr) {
        Log(2, "event namespace '%s' (mod '%s') contains a dot - a namespace name is the part "
               "before the dot, so an id would read '%s.<n>.<n>' - refused",
            name, g_currentMod, name);
        return -1;
    }
    if (!g_eventWired) {
        Log(2, "event namespace '%s' (mod '%s'): the event engine is not wired in this load - "
               "no range",
            name, g_currentMod);
        return -1;
    }

    IdNamespace* existing = FindIdNamespace(name);
    if (existing != nullptr) {
        if (std::strcmp(existing->owner, g_currentMod) != 0) {
            Log(2, "event namespace '%s' is already declared by mod '%s' - mod '%s' gets no "
                   "range, so no event of its own can be written at %s.<n>",
                name, existing->owner, g_currentMod, name);
            return -1;
        }
        NoteContentApplied(g_currentMod, "namespaces", name, existing->base);
        return existing->base;
    }
    try {
        g_idNamespaces.reserve(g_idNamespaces.size() + 1);
    } catch (...) {
        Log(2, "event namespace '%s' (mod '%s'): the namespace table could not grow past %zu "
               "entries - no range",
            name, g_currentMod, g_idNamespaces.size());
        return -1;
    }

    std::int32_t base = 0;
    bool shared = false;
    if (!TakeEventRange(name, true, &base, &shared)) return -1;

    g_idNamespaces.emplace_back();
    IdNamespace& range = g_idNamespaces.back();
    std::snprintf(range.name, sizeof(range.name), "%s", name);
    std::snprintf(range.owner, sizeof(range.owner), "%s", g_currentMod);
    range.base = base;

    if (shared) {
        Log(0, "event namespace '%s' (mod '%s'): base %d, shared with the script's own "
               "declaration - ids format as %s.<n>",
            name, g_currentMod, base, name);
    } else {
        Log(0, "event id range for namespace '%s' (mod '%s'): base %d, %d ids from the "
               "namespace counter, which is now %d",
            name, g_currentMod, base, kNamespaceBlock, base + kNamespaceBlock);
    }
    NoteContentApplied(g_currentMod, "namespaces", name, base);
    return base;
}

// A collision is refused: the engine copies a later definition over the earlier object and prints "Event is defined more than once".
unsigned char __cdecl TableRegisterEventAt(const char* name, const char* namespaceName,
                                           int ordinal, const char* title, const char* desc,
                                           void* triggerBody, void* triggerState, int hideWindow,
                                           const EventOptionSpec* options, int optionCount) {
    NoteContentDeclared(g_currentMod, "events", name);
    const char* modId = nullptr;
    if (!ValidateEventRequest(name, modId, title, desc, triggerBody, triggerState, hideWindow,
                              options, optionCount, /*allowExistingName=*/true))
        return 0;

    if (namespaceName == nullptr || namespaceName[0] == '\0') {
        Log(2, "event '%s' (mod '%s') names no namespace - refused", name, modId);
        return 0;
    }
    const IdNamespace* range = FindIdNamespace(namespaceName);
    if (range == nullptr || std::strcmp(range->owner, g_currentMod) != 0) {
        Log(2, "event '%s' (mod '%s') refused: namespace '%s' was not declared by this mod - "
               "call Namespace first",
            name, modId, namespaceName);
        return 0;
    }
    if (ordinal < 0 || ordinal >= kNamespaceBlock) {
        Log(2, "event %s.%d (mod '%s') refused: the ordinal is outside 0..%d, the block the "
               "engine numbers a namespace with",
            namespaceName, ordinal, modId, kNamespaceBlock - 1);
        return 0;
    }
    const std::int32_t id = range->base + ordinal;

    EventRecord* sameName = FindEvent(name);
    if (sameName != nullptr && sameName->id != id) {
        Log(2, "event '%s' is already defined (mod '%s') - the second definition (mod '%s') is "
               "refused",
            name, sameName->source, modId);
        return 0;
    }

    char idLabel[ck2net::kKeyTextMax + 1] = {};
    std::snprintf(idLabel, sizeof(idLabel), "%s.%d", namespaceName, ordinal);

    void* manager = EventManager();
    if (manager == nullptr) {
        Log(2, "event %s (mod '%s') refused: the event manager is unavailable - nothing "
               "registered",
            idLabel, modId);
        return 0;
    }

    void* existing = g_eventLookup != nullptr ? g_eventLookup(manager, id) : nullptr;
    if (existing == nullptr) {
        if (sameName != nullptr) {
            Log(2, "event %s (mod '%s') refused: id %d is already event '%s' (mod '%s') and "
                   "the engine's id table does not resolve it - nothing overwritten",
                idLabel, modId, id, sameName->name, sameName->source);
            return 0;
        }
        return RegisterEventBuild(name, modId, id, title, desc, triggerBody, triggerState,
                                  hideWindow, options, optionCount, idLabel);
    }

    if (g_eventCopyOver == nullptr) {
        Log(2, "event %s (mod '%s') refused: id %d already resolves in the engine's id table "
               "and the duplicate take-over did not resolve in this load - nothing "
               "overwritten",
            idLabel, modId, id);
        return 0;
    }
    const std::size_t eventCountBefore = g_events.size();
    EventRecord* replacedBefore = sameName != nullptr ? sameName : FindEventById(id);
    const std::size_t replacedIndex =
        replacedBefore != nullptr
            ? static_cast<std::size_t>(replacedBefore - g_events.data())
            : eventCountBefore;
    if (RegisterEventBuild(name, modId, id, title, desc, triggerBody, triggerState, hideWindow,
                           options, optionCount, idLabel, /*place=*/false) == 0) {
        return 0;
    }

    EventRecord& ours = g_events.back();
    EventRecord* replaced = replacedIndex < eventCountBefore ? &g_events[replacedIndex] : nullptr;
    const std::size_t freshOptions = ours.optionCount;
    void* source = ours.object;
    g_eventCopyOver(existing, source);
    DestroyEventObject(source);
    ours.object = existing;

// The take-over moves pointers rather than copying them, so the survivor is checked to hold this record's entries.
    const auto* surviving = static_cast<const unsigned char*>(existing);
    void* movedTrigger = *reinterpret_cast<void* const*>(surviving + kEventTriggerOffset);
    void* movedDesc = nullptr;
    if (*reinterpret_cast<void* const*>(surviving + kEventDescVectorOffset) != nullptr) {
        movedDesc = **reinterpret_cast<void* const* const*>(surviving + kEventDescVectorOffset);
    }
    if (ours.trigger != nullptr && movedTrigger != ours.trigger) {
        Log(2, "event %s (mod '%s'): the take-over did not move the trigger block onto the "
               "surviving object (+0xF8 holds %p, this record built %p) - the override is "
               "registered but its gate is not the one this build made",
            idLabel, modId, movedTrigger, ours.trigger);
    }
    if (movedDesc != ours.desc) {
        Log(2, "event %s (mod '%s'): the take-over did not move the description entry onto "
               "the surviving object (+0x108 holds %p, this record built %p) - the event "
               "keeps the text it had",
            idLabel, modId, movedDesc, ours.desc);
    }

    if (replaced != nullptr) {
        char replacedName[ck2net::kKeyTextMax + 1] = {};
        char replacedMod[ck2net::kModIdMax + 1] = {};
        std::snprintf(replacedName, sizeof(replacedName), "%s", replaced->name);
        std::snprintf(replacedMod, sizeof(replacedMod), "%s", replaced->source);
        for (std::size_t option = 0; option < replaced->optionCount; ++option) {
            DestroyEventEntry(replaced->optionText[option]);
        }
        DestroyEventEntry(replaced->title);
        DestroyEventEntry(replaced->desc);
        g_events[replacedIndex] = g_events.back();
        g_events.pop_back();
        Log(0, "event %s (mod '%s') overrides event '%s' (mod '%s') at id %d: object %p kept, "
               "%zu option(s)",
            idLabel, modId, replacedName, replacedMod, id, existing, freshOptions);
        return 1;
    }

    Log(0, "event %s (mod '%s') overrides the event the load already had at id %d: object "
           "%p, %zu option(s)",
        idLabel, modId, id, existing, freshOptions);
    return 1;
}

// Makes a registered event selectable by MTTH: +0x2C1 bit0 cleared, +0x2C0 bit0 set, +0x1F0 = days.
// The builder buckets it; with no religion scope and no other flag that is manager+0x40, the daily MTTH vector.
// The rebuild after Configure puts the event there even when the campaign entry already ran.
unsigned char __cdecl TableSetEventTime(const char* name, int timeKind, int timeDays) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (name == nullptr || name[0] == '\0') {
        Log(2, "an event time block was set without a name - refused");
        return 0;
    }
    if (timeKind == 0) return 1;  // no time block: the event stays triggered-only
    if (timeKind != 1) {
        Log(2, "event '%s' (mod '%s'): time block kind %d is not mean_time_to_happen - "
               "refused",
            name, modId, timeKind);
        return 0;
    }
    if (timeDays < 1) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen with no days - refused "
               "(the selection path would never offer a 0-day event)",
            name, modId);
        return 0;
    }
    if (g_courtiersMtthEvents == nullptr) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen, but "
               "COURTIERS_MTTTH_EVENTS did not resolve through CK2AL - refused; the event "
               "stays triggered-only and fires when named",
            name, modId);
        return 0;
    }
    std::uint8_t courtiersMtth = 1;
    __try {
        courtiersMtth = *g_courtiersMtthEvents;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen, but "
               "COURTIERS_MTTTH_EVENTS could not be read - refused; the event stays "
               "triggered-only and fires when named",
            name, modId);
        return 0;
    }
    if (courtiersMtth == 0) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen, but "
               "NEngine.COURTIERS_MTTTH_EVENTS is 0 - refused; the engine's builder frees a "
               "non-triggered-only event with no religion scope, so the event stays "
               "triggered-only and fires when named",
            name, modId);
        return 0;
    }
    if (!g_eventWired || g_eventIndexBuild == nullptr) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen, but the pulse/MTTH index "
               "builder (0x1406CF630) did not resolve in this load - refused; the event still "
               "fires explicitly",
            name, modId);
        return 0;
    }
    EventRecord* record = FindEvent(name);
    if (record == nullptr) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen before it is registered - "
               "refused",
            name, modId);
        return 0;
    }

    auto* bytes = static_cast<unsigned char*>(record->object);
    bytes[kEventTriggeredOnlyOffset] &= static_cast<unsigned char>(~0x01);
    bytes[kEventTimeBlockOffset] |= 0x01;
    *reinterpret_cast<std::int32_t*>(bytes + kEventMtthDaysOffset) = timeDays;
    g_eventIndexDirty = true;

    Log(0, "event '%s' (mod '%s'): mean_time_to_happen = %d day(s); the index rebuild after "
           "Configure puts it in the MTTH bucket",
        name, modId, timeDays);
    return 1;
}

// The author's is_triggered_only at +0x2C1 bit0, written after the time block so it is the last word on
// the bit. The engine's parser accepts it beside a live time block and only warns about the order
// (0x1406C7DD0#L663-L693, #L770-L796); its index builder files such an event in the triggered-only view
// alone (0x1406CF630#L101-L102, #L166-L188), so the mean_time_to_happen is never offered by the pool.
unsigned char __cdecl TableSetEventTriggeredOnly(const char* name, int triggeredOnly) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (name == nullptr || name[0] == '\0') {
        Log(2, "an is_triggered_only value was set without a name - refused");
        return 0;
    }
    if (triggeredOnly != 0 && triggeredOnly != 1) {
        Log(2, "event '%s' (mod '%s'): is_triggered_only %d is neither 0 nor 1 - refused", name,
            modId, triggeredOnly);
        return 0;
    }
    EventRecord* record = FindEvent(name);
    if (record == nullptr) {
        Log(2, "event '%s' (mod '%s') sets is_triggered_only before it is registered - refused",
            name, modId);
        return 0;
    }

    if (triggeredOnly == 0) {
        // The builder frees a non-triggered-only event with no religion gate when the rule is 0
        // (0x1406CF630#L131-L138): the same refusal TableSetEventTime makes for the MTTH bit.
        if (g_courtiersMtthEvents == nullptr) {
            Log(2, "event '%s' (mod '%s') clears is_triggered_only, but COURTIERS_MTTTH_EVENTS did "
                   "not resolve through CK2AL - refused; the event stays triggered-only and fires "
                   "when named",
                name, modId);
            return 0;
        }
        std::uint8_t courtiersMtth = 1;
        __try {
            courtiersMtth = *g_courtiersMtthEvents;
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Log(2, "event '%s' (mod '%s') clears is_triggered_only, but COURTIERS_MTTTH_EVENTS "
                   "could not be read - refused; the event stays triggered-only and fires when "
                   "named",
                name, modId);
            return 0;
        }
        if (courtiersMtth == 0) {
            Log(2, "event '%s' (mod '%s') clears is_triggered_only, but "
                   "NEngine.COURTIERS_MTTTH_EVENTS is 0 - refused; the engine's builder frees a "
                   "non-triggered-only event with no religion scope, so the event stays "
                   "triggered-only and fires when named",
                name, modId);
            return 0;
        }
    }

    auto* bytes = static_cast<unsigned char*>(record->object);
    const bool wasSet = (bytes[kEventTriggeredOnlyOffset] & 0x01) != 0;
    if (triggeredOnly != 0)
        bytes[kEventTriggeredOnlyOffset] |= 0x01;
    else
        bytes[kEventTriggeredOnlyOffset] &= static_cast<unsigned char>(~0x01);
    if (wasSet != (triggeredOnly != 0)) g_eventIndexDirty = true;

    if (triggeredOnly != 0 && (bytes[kEventTimeBlockOffset] & 0x01) != 0) {
        Log(1, "event '%s' (mod '%s'): is_triggered_only = yes beside a live mean_time_to_happen - "
               "the engine's parser writes both bits and warns 'is_triggered_only should always come "
               "before mean_time_to_happen' (0x1406C7DD0#L663-L693); its index builder files such an "
               "event in the triggered-only view alone (0x1406CF630#L101-L102, #L166-L188), so the "
               "pool never offers it and the MTTH is inert",
            name, modId);
    }

    Log(0, "event '%s' (mod '%s'): is_triggered_only = %s at +0x%zx (the definition set it)%s",
        name, modId, triggeredOnly != 0 ? "yes" : "no", kEventTriggeredOnlyOffset,
        wasSet != (triggeredOnly != 0) ? "; the index rebuild moves it to its bucket" : "");
    return 1;
}

// The block name's only job at load is choosing this number (0x1406CC5B0#L540-L562); the window
// builder reads it back (0x1406EAA00#L691-L729). Kind 0 is what the ctor seeds, so a plain
// character_event needs no call.
unsigned char __cdecl TableSetEventKind(const char* name, int kind) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (name == nullptr || name[0] == '\0') {
        Log(2, "an event kind was set without a name - refused");
        return 0;
    }
    if (kind < 0 || kind > kEventKindMax) {
        Log(2, "event '%s' (mod '%s'): kind %d is outside 0..%d - refused; the event keeps the "
               "kind it had",
            name, modId, kind, kEventKindMax);
        return 0;
    }
    EventRecord* record = FindEvent(name);
    if (record == nullptr) {
        Log(2, "event '%s' (mod '%s') names a kind before it is registered - refused", name,
            modId);
        return 0;
    }

    auto* bytes = static_cast<unsigned char*>(record->object);
    *reinterpret_cast<std::int32_t*>(bytes + kEventKindOffset) = kind;

    Log(0, "event '%s' (mod '%s'): kind %d at +0x%zx", name, modId, kind, kEventKindOffset);
    return 1;
}

// The parser's own two stores: `border` is an assign into the string at +0x220 (0x1406C7DD0#L903), and
// `picture` is one 0xd0 entry built by the engine's shorthand ctor and pushed into the vector at +0x138
// (0x1406C7DD0#L428-L445). A C# name goes through the same ctor, so the entry is the parser's own.
unsigned char __cdecl TableSetEventVisuals(const char* name, const char* picture,
                                           const char* border) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (name == nullptr || name[0] == '\0') {
        Log(2, "event visuals were set without a name - refused");
        return 0;
    }
    EventRecord* record = FindEvent(name);
    if (record == nullptr) {
        Log(2, "event '%s' (mod '%s') names visuals before it is registered - refused", name,
            modId);
        return 0;
    }
    if ((picture == nullptr || picture[0] == '\0') && (border == nullptr || border[0] == '\0'))
        return 1;
    if (g_assign == nullptr || g_pushBack == nullptr) {
        Log(2, "event '%s' (mod '%s'): the string assign or the vector push did not resolve in "
               "this load - no visuals",
            name, modId);
        return 0;
    }

    auto* bytes = static_cast<unsigned char*>(record->object);
    if (border != nullptr && border[0] != '\0') {
        g_assign(bytes + kEventBorderOffset, border, std::strlen(border));
    }

    if (picture != nullptr && picture[0] != '\0') {
        // The same 0xd0 picker `title = KEY` builds: one entry, no trigger, so it always matches.
        void* entry = MakeEventPicker(picture);
        if (entry == nullptr) {
            Log(2, "event '%s' (mod '%s'): the picture entry could not be built - border only",
                name, modId);
            return 0;
        }
        void* value = entry;
        g_pushBack(bytes + kEventPictureVectorOffset, &value);
        if (!VectorHas(bytes + kEventPictureVectorOffset, entry)) {
            Log(2, "event '%s' (mod '%s'): the picture entry was built but not appended - border "
                   "only",
                name, modId);
            return 0;
        }
    }

    Log(0, "event '%s' (mod '%s'): picture %s, border %s", name, modId,
        picture != nullptr && picture[0] != '\0' ? picture : "none",
        border != nullptr && border[0] != '\0' ? border : "none");
    return 1;
}

// The event owns the container (its dtor destroys +0xE0): the caller stores it and keeps no second owner.
void* MakeEventImmediate(const char* eventName, void* body, void* state) {
    void* memory = g_decisionAlloc(kOptionSize);
    if (memory == nullptr) {
        Log(2, "event '%s' (mod '%s'): no memory for the %zu byte immediate container",
            eventName, g_currentMod, kOptionSize);
        return nullptr;
    }
    void* option = g_eventOptionCtor(memory, nullptr, nullptr, nullptr);
    if (option == nullptr || *static_cast<void**>(option) != g_eventOptionVtable) {
        g_decisionFree(memory);
        Log(2, "event '%s' (mod '%s'): the option ctor did not produce the resolved vtable "
               "for the immediate container",
            eventName, g_currentMod);
        return nullptr;
    }

// A null +0x100 means the class did not resolve: pushing there would write at the object base.
    unsigned char* effectBlock = static_cast<unsigned char*>(option) + kOptionEffectOffset;
    if (*reinterpret_cast<void**>(effectBlock) == nullptr) {
        DestroyEventObject(option);
        Log(2, "event '%s' (mod '%s'): the immediate's effect block at option+0x100 is null - "
               "the effect block class did not resolve",
            eventName, g_currentMod);
        return nullptr;
    }

    void* effect = MakeDecisionClause(eventName, CK2NET_CLAUSE_EFFECT, body, state, nullptr);
    if (effect == nullptr) {
        DestroyEventObject(option);
        Log(2, "event '%s' (mod '%s'): the immediate effect clause could not be built",
            eventName, g_currentMod);
        return nullptr;
    }
    void* effectValue = effect;
    g_pushBack(effectBlock + kBlockChildrenOffset, &effectValue);
    if (!VectorHas(effectBlock + kBlockChildrenOffset, effect)) {
        DestroyDecisionClause(effect);
        DestroyEventObject(option);
        Log(2, "event '%s' (mod '%s'): the immediate effect was not appended",
            eventName, g_currentMod);
        return nullptr;
    }
    return option;
}

// The parser's slot is one pointer, so a second immediate would replace the first body; the host refuses it.
unsigned char __cdecl TableSetEventImmediate(const char* name, void* body, void* state) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";

    if (name == nullptr || name[0] == '\0') {
        Log(2, "an event immediate was set without a name - refused");
        return 0;
    }
    if (!g_eventWired) {
        Log(2, "event '%s' (mod '%s') declares an immediate, but the event engine is not "
               "wired in this load - refused",
            name, modId);
        return 0;
    }
    if (body == nullptr || state == nullptr) {
        Log(2, "event '%s' (mod '%s'): an immediate needs a body and its state - refused",
            name, modId);
        return 0;
    }
    EventRecord* record = FindEvent(name);
    if (record == nullptr) {
        Log(2, "event '%s' (mod '%s') declares an immediate before it is registered - refused",
            name, modId);
        return 0;
    }

    auto* bytes = static_cast<unsigned char*>(record->object);
    if (*reinterpret_cast<void**>(bytes + kEventImmediateOffset) != nullptr) {
        Log(2, "event '%s' (mod '%s') already has an immediate - the second is refused",
            name, modId);
        return 0;
    }

    void* option = MakeEventImmediate(name, body, state);
    if (option == nullptr) {
        Log(2, "event '%s' (mod '%s'): the immediate container could not be built - nothing "
               "attached",
            name, modId);
        return 0;
    }
    *reinterpret_cast<void**>(bytes + kEventImmediateOffset) = option;

    Log(0, "event '%s' (mod '%s'): immediate body attached at event+0xE0 (textless 0x1B8 "
           "container, %zu option(s) stay in +0x150)",
        name, modId, record->optionCount);
    return 1;
}

// 0x68 entries: CClause base ctor, factor at +0x60 in thousandths; the evaluator multiplies MTTH by factor/1000.
unsigned char __cdecl TableSetEventTimeModifiers(const char* name,
                                                 const EventTimeModifierSpec* specs,
                                                 int count) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    if (name == nullptr || name[0] == '\0' || specs == nullptr || count < 1) {
        Log(2, "a mean_time_to_happen modifier list was set without a name or entries - "
               "refused");
        return 0;
    }
    if (!g_eventWired || g_eventTimeEntryCtor == nullptr ||
        g_eventTimeEntryVtable == nullptr || g_pushBack == nullptr) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen.modifier, but the entry "
               "class did not resolve in this load - refused; the base MTTH still works",
            name, modId);
        return 0;
    }
    EventRecord* record = FindEvent(name);
    if (record == nullptr) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen.modifier before it is "
               "registered - refused",
            name, modId);
        return 0;
    }
    auto* event = static_cast<unsigned char*>(record->object);
    if ((event[kEventTimeBlockOffset] & 0x01) == 0) {
        Log(2, "event '%s' (mod '%s') declares mean_time_to_happen.modifier before its time "
               "block - refused",
            name, modId);
        return 0;
    }
    std::vector<void*> entries;
    try {
        entries.resize(static_cast<std::size_t>(count), nullptr);
    } catch (...) {
        Log(2, "event '%s' (mod '%s'): no memory for %d mean_time_to_happen modifier(s) - refused",
            name, modId, count);
        return 0;
    }
    int built = 0;
    for (int index = 0; index < count; ++index) {
        void* memory = g_decisionAlloc(kEventTimeEntryAllocSize);
        if (memory == nullptr) {
            Log(2, "event '%s' (mod '%s'): no memory for a mean_time_to_happen modifier - "
                   "refused",
                name, modId);
            for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
            return 0;
        }
        void* entry = g_eventTimeEntryCtor(memory, 0xffffffff);
        if (entry == nullptr) {
            g_decisionFree(memory);
            Log(2, "event '%s' (mod '%s'): the MTTH modifier ctor produced nothing - refused",
                name, modId);
            for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
            return 0;
        }
        *static_cast<void**>(entry) = g_eventTimeEntryVtable;
        *reinterpret_cast<std::int32_t*>(static_cast<unsigned char*>(entry) +
                                         kEventTimeEntryFactorOffset) = specs[index].factor;
        if (specs[index].body != nullptr) {
            void* clause = MakeEventTriggerClause(name, specs[index].body, specs[index].state);
            if (clause == nullptr) {
                DestroyDecisionClause(entry);
                Log(2, "event '%s' (mod '%s'): a mean_time_to_happen modifier trigger could "
                       "not be built - refused",
                    name, modId);
                for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
                return 0;
            }
            void* value = clause;
            g_pushBack(static_cast<unsigned char*>(entry) + kEventTimeEntryChildrenOffset, &value);
            if (!VectorHas(static_cast<unsigned char*>(entry) + kEventTimeEntryChildrenOffset,
                           clause)) {
                DestroyDecisionClause(clause);
                DestroyDecisionClause(entry);
                Log(2, "event '%s' (mod '%s'): a mean_time_to_happen modifier trigger was not "
                       "appended - refused",
                    name, modId);
                for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
                return 0;
            }
        }
        entries[built++] = entry;
    }

    auto* base = event + kEventModifierOffset;
    for (int index = 0; index < built; ++index) {
        void* value = entries[index];
        g_pushBack(base + kEventModifierEntriesOffset, &value);
        if (!VectorHas(base + kEventModifierEntriesOffset, entries[index])) {
            Log(2, "event '%s' (mod '%s'): a mean_time_to_happen modifier was not appended - "
                   "refused",
                name, modId);
            for (int done = index; done < built; ++done) DestroyDecisionClause(entries[done]);
            return 0;
        }
    }

    Log(0, "event '%s' (mod '%s'): %d mean_time_to_happen modifier(s) appended to the block",
        name, modId, built);
    return 1;
}

// Entries and base trigger clauses created by SetScoreBlock (the plugin's own weighted-block
// builder) are the only ones a replacement may destroy. A parsed weighted block's entries vector
// also holds pointers to scripted_score_values entries shared with every other block that
// references the score value (0x14082DCE0#L95-L117 pushes those entries straight into block+0x10),
// and its base trigger children vector holds pointers to the score value's top-level trigger
// children (0x14082DCE0#L106-L141); the engine's own block destructor (0x14082DC40) never destroys
// entries, it only frees the pointer array, and the score value keeps owning its trigger children.
namespace {
std::vector<void*> g_ownedScoreEntries;
std::vector<void*> g_ownedScoreBaseTriggers;

void RememberOwnedScoreEntry(void* entry) {
    if (entry != nullptr) g_ownedScoreEntries.push_back(entry);
}

void RememberOwnedScoreBaseTrigger(void* clause) {
    if (clause != nullptr) g_ownedScoreBaseTriggers.push_back(clause);
}
}  // namespace

bool TakeOwnedScoreEntry(void* entry) {
    if (entry == nullptr) return false;
    for (auto it = g_ownedScoreEntries.begin(); it != g_ownedScoreEntries.end(); ++it) {
        if (*it == entry) {
            g_ownedScoreEntries.erase(it);
            return true;
        }
    }
    return false;
}

bool TakeOwnedScoreBaseTrigger(void* clause) {
    if (clause == nullptr) return false;
    for (auto it = g_ownedScoreBaseTriggers.begin(); it != g_ownedScoreBaseTriggers.end(); ++it) {
        if (*it == clause) {
            g_ownedScoreBaseTriggers.erase(it);
            return true;
        }
    }
    return false;
}

// A weighted CEventModifier: base float at +0x88, base trigger at +0x28, 0x68 entries at +0x10.
// ai_will_do's own parser writes the float (0x14082EEE0); third_party_score and ai_acceptance
// share the class shape but their parser writes an int at the same +0x88 (0x14082ED00#L49; the
// day-scaled keys write the same slot at #L36).
bool SetScoreBlock(void* blockVoid, const char* name, const char* slotName, const char* modId,
                   float factor, void* body, void* state, const EventTimeModifierSpec* specs,
                   int count, bool factorIsFloat) {
    auto* block = static_cast<unsigned char*>(blockVoid);
    if (g_eventTimeEntryCtor == nullptr || g_eventTimeEntryVtable == nullptr ||
        g_pushBack == nullptr) {
        Log(2, "'%s' (mod '%s') declares %s, but the modifier entry class did not resolve - "
               "refused",
            name, modId, slotName);
        return false;
    }
    std::vector<void*> entries;
    if (specs != nullptr && count > 0) {
        try {
            entries.resize(static_cast<std::size_t>(count), nullptr);
        } catch (...) {
            Log(2, "'%s' (mod '%s'): no memory for %d %s modifier(s) - refused", name, modId,
                count, slotName);
            return false;
        }
    }
    int built = 0;
    for (int index = 0; specs != nullptr && index < count; ++index) {
        void* memory = g_decisionAlloc(kEventTimeEntryAllocSize);
        if (memory == nullptr) {
            Log(2, "'%s' (mod '%s'): no memory for a %s modifier - refused", name, modId,
                slotName);
            for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
            return false;
        }
        void* entry = g_eventTimeEntryCtor(memory, 0xffffffff);
        if (entry == nullptr) {
            g_decisionFree(memory);
            Log(2, "'%s' (mod '%s'): the %s entry ctor produced nothing - refused", name, modId,
                slotName);
            for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
            return false;
        }
        *static_cast<void**>(entry) = g_eventTimeEntryVtable;
        *reinterpret_cast<std::int32_t*>(static_cast<unsigned char*>(entry) +
                                         kEventTimeEntryFactorOffset) = specs[index].factor;
        if (specs[index].body != nullptr) {
            void* clause = MakeEventTriggerClause(name, specs[index].body, specs[index].state);
            if (clause == nullptr) {
                DestroyDecisionClause(entry);
                Log(2, "'%s' (mod '%s'): a %s modifier trigger could not be built - refused",
                    name, modId, slotName);
                for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
                return false;
            }
            void* value = clause;
            g_pushBack(static_cast<unsigned char*>(entry) + kEventTimeEntryChildrenOffset, &value);
            if (!VectorHas(static_cast<unsigned char*>(entry) + kEventTimeEntryChildrenOffset,
                           clause)) {
                DestroyDecisionClause(clause);
                DestroyDecisionClause(entry);
                Log(2, "'%s' (mod '%s'): a %s modifier trigger was not appended - refused", name,
                    modId, slotName);
                for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
                return false;
            }
        }
        entries[built++] = entry;
    }

    void* baseClause = nullptr;
    if (body != nullptr) {
        baseClause = MakeEventTriggerClause(name, body, state);
        if (baseClause == nullptr) {
            Log(2, "'%s' (mod '%s'): the %s base trigger could not be built - refused", name,
                modId, slotName);
            for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
            return false;
        }
    }

// Rollback is by count, not by a saved end pointer: push_back may reallocate.
    auto* entriesVector = block + kEventModifierEntriesOffset;
    auto* triggerVector = block + kEventModifierTriggerOffset + kBlockChildrenOffset;
    const std::size_t entriesBefore = VectorCount(entriesVector);
    const std::size_t triggerBefore = VectorCount(triggerVector);
    const std::uint32_t factorBefore =
        *reinterpret_cast<std::uint32_t*>(block + kEventModifierBaseOffset);

    if (baseClause != nullptr) {
        void* value = baseClause;
        g_pushBack(triggerVector, &value);
        if (!VectorHas(triggerVector, baseClause)) {
            VectorTruncate(triggerVector, triggerBefore);
            DestroyDecisionClause(baseClause);
            Log(2, "'%s' (mod '%s'): the %s base trigger was not appended - refused", name,
                modId, slotName);
            for (int done = 0; done < built; ++done) DestroyDecisionClause(entries[done]);
            return false;
        }
    }

    int appended = 0;
    for (int index = 0; index < built; ++index) {
        void* value = entries[index];
        g_pushBack(entriesVector, &value);
        if (!VectorHas(entriesVector, entries[index])) {
            VectorTruncate(entriesVector, entriesBefore);
            for (int done = 0; done < appended; ++done) DestroyDecisionClause(entries[done]);
            if (baseClause != nullptr) {
                VectorTruncate(triggerVector, triggerBefore);
                DestroyDecisionClause(baseClause);
            }
            *reinterpret_cast<std::uint32_t*>(block + kEventModifierBaseOffset) = factorBefore;
            for (int done = index; done < built; ++done) DestroyDecisionClause(entries[done]);
            Log(2, "'%s' (mod '%s'): a %s modifier was not appended - refused", name, modId,
                slotName);
            return false;
        }
        ++appended;
    }

    if (factorIsFloat) {
        const float value = factor;
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        *reinterpret_cast<std::uint32_t*>(block + kEventModifierBaseOffset) = bits;
    } else {
        *reinterpret_cast<std::int32_t*>(block + kEventModifierBaseOffset) =
            static_cast<std::int32_t>(factor);
    }
    for (int index = 0; index < appended; ++index) RememberOwnedScoreEntry(entries[index]);
    RememberOwnedScoreBaseTrigger(baseClause);
    return true;
}

unsigned char __cdecl TableSetEventOptionScore(const char* name, int optionIndex, float factor,
                                               void* body, void* state,
                                               const EventTimeModifierSpec* specs, int count) {
    const char* modId = g_currentMod[0] != '\0' ? g_currentMod : "?";
    if (name == nullptr || name[0] == '\0') {
        Log(2, "an event option ai_chance was set without an event name - refused");
        return 0;
    }
    EventRecord* record = FindEvent(name);
    if (record == nullptr) {
        Log(2, "event '%s' (mod '%s') declares an option ai_chance before it is registered - "
               "refused",
            name, modId);
        return 0;
    }
    if (optionIndex < 0 || static_cast<std::size_t>(optionIndex) >= record->optionCount ||
        record->options[optionIndex] == nullptr) {
        Log(2, "event '%s' (mod '%s') option %d: no such option for ai_chance - refused", name,
            modId, optionIndex + 1);
        return 0;
    }
    auto* option = static_cast<unsigned char*>(record->options[optionIndex]);
    if (!SetScoreBlock(option + 0x10, name, "ai_chance", modId, factor, body, state, specs,
                       count)) {
        return 0;
    }
    Log(0, "event '%s' (mod '%s'): option %d ai_chance factor %.3f, %d modifier(s)", name, modId,
        optionIndex + 1, factor, specs != nullptr && count > 0 ? count : 0);
    return 1;
}


}  // namespace ck2net_internal
