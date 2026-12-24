#include "ck2net_internal.h"
#include "ck2net_character_internal.h"

namespace ck2net_internal {

namespace {

// The manager's view vectors: +0x28 kind 4, +0x40 MTTH, +0x58 only_rulers, +0x70 only_playable, +0x88 triggered-only.
constexpr std::size_t kEventViewOffsets[] = {0x28, 0x40, 0x58, 0x70, 0x88, 0xA0};

bool AnyEventViewNonEmpty(void* manager) {
    auto* base = static_cast<unsigned char*>(manager);
    for (std::size_t offset : kEventViewOffsets) {
        auto** begin = *reinterpret_cast<void***>(base + offset);
        auto** end = *reinterpret_cast<void***>(base + offset + 8);
        if (begin != nullptr && end != nullptr && begin != end) return true;
    }
    return false;
}

// The bucket the engine's builder would choose for one event (0x1406CF630#L110-L190).
std::size_t BucketOffsetForEvent(void* event) {
    auto* bytes = static_cast<unsigned char*>(event);
    if ((bytes[kEventTriggeredOnlyOffset] & 0x01) != 0) return 0x88;
    if (*reinterpret_cast<std::int32_t*>(bytes + kEventKindOffset) == 4) return 0x28;
    if ((bytes[kEventTriggeredOnlyOffset] & 0x80) != 0) return 0x70;      // only_playable
    if ((bytes[kEventTriggeredOnlyOffset + 1] & 0x08) != 0) return 0xA0;  // is_part_of_plot
    if ((bytes[kEventTriggeredOnlyOffset] & 0x20) != 0) return 0x58;      // only_rulers
    return 0x40;
}

bool InsertEventIntoView(void* manager, void* event, std::size_t offset) {
    auto* vector = static_cast<unsigned char*>(manager) + offset;
    if (VectorHas(vector, event)) return true;
    void* value = event;
    g_pushBack(vector, &value);
    return VectorHas(vector, event);
}

// A bare number is the id; `ns.N` is the namespace's base plus N (0x1406CC5B0#L441), which is why
// anything below kFirstNamespaceBase is un-namespaced.
bool EventIdFromName(void* manager, const char* name, std::int32_t& out) {
    out = 0;
    if (manager == nullptr || name == nullptr || name[0] == '\0') return false;

    const char* dot = std::strchr(name, '.');
    const char* digits = name;
    std::int64_t limit = kFirstNamespaceBase;
    if (dot != nullptr) {
        if (dot == name || dot[1] == '\0') return false;
        if (g_eventNamespaceFind == nullptr) return false;
        std::string namespaceName(name, static_cast<std::size_t>(dot - name));
        void* entry = g_eventNamespaceFind(manager, &namespaceName);
        if (entry == nullptr) return false;
        const std::int32_t base = *reinterpret_cast<const std::int32_t*>(
            static_cast<unsigned char*>(entry) + kNamespaceBaseOffset);
        if (base < kFirstNamespaceBase || (base - kFirstNamespaceBase) % kNamespaceBlock != 0)
            return false;
        out = base;
        digits = dot + 1;
        limit = kNamespaceBlock;
    }

    std::int64_t ordinal = 0;
    for (const char* digit = digits; *digit != '\0'; ++digit) {
        if (*digit < '0' || *digit > '9') return false;
        ordinal = ordinal * 10 + (*digit - '0');
        if (ordinal >= limit) return false;
    }
    out = static_cast<std::int32_t>(out + ordinal);
    return true;
}

}  // namespace

// The engine's builder (FUN_1406CF630) is safe only with COURTIERS_MTTTH_EVENTS = 1: with 0 it frees an event
// and leaves the pointer in the vector, so a second pass walks freed memory.
bool RebuildEventIndex() {
    if (!g_eventIndexDirty) return true;
    if (!g_eventWired) {
        Log(2, "event index: a mean_time_to_happen event is waiting, but the event engine is "
               "not wired - it stays out of the bucket this load");
        return false;
    }
    void* manager = EventManager();
    if (manager == nullptr) {
        Log(2, "event index: the event manager is unavailable - the MTTH event stays out of "
               "the bucket this load");
        return false;
    }

    if (AnyEventViewNonEmpty(manager)) {
        if (g_eventIndexBuild == nullptr) {
            Log(2, "event index: a build already ran, but the builder did not resolve - the "
                   "MTTH event stays out of the bucket this load");
            return false;
        }
        g_eventIndexBuild(manager);
        g_eventIndexDirty = false;
        g_eventIndexRebuildRan.store(true, std::memory_order_release);
        Log(0, "event index rebuilt after Configure through the engine's own builder: the "
               "MTTH event is in the bucket the selection path reads");
        return true;
    }

    if (g_eventAvailable == nullptr) {
        Log(2, "event index: the availability gate did not resolve - the MTTH event is not "
               "inserted; it stays out of the bucket this load");
        return false;
    }
    bool all = true;
    for (std::size_t index = 0; index < g_events.size(); ++index) {
        void* event = g_events[index].object;
        if (event == nullptr) continue;
        if (g_eventAvailable(event) == 0) {
            Log(1, "event '%s' (mod '%s') fails the engine's availability gate (DLC) - it is "
                   "not inserted into the MTTH bucket",
                g_events[index].name, g_events[index].source);
            continue;
        }
        if (!InsertEventIntoView(manager, event, BucketOffsetForEvent(event))) all = false;
    }
    g_eventIndexDirty = false;
    if (!all) {
        Log(2, "event index: a host event could not be inserted into its bucket - it fires "
               "only when named this load");
        return false;
    }
    g_eventIndexRebuildRan.store(true, std::memory_order_release);
    Log(0, "event index: the host's events inserted into the buckets the selection paths "
           "read (no build yet; the campaign entry's build re-buckets them)");
    return true;
}


bool ResolveFireTarget(const char* name, void* character, FireTarget& target) {
    if (!g_eventWired) {
        Log(2, "event '%s' fired, but the event engine is not wired in this load - no fire",
            name != nullptr ? name : "?");
        return false;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(2, "an event was fired without a name - no fire");
        return false;
    }

    const Ck2NetClauseAttribution* attribution =
        g_clauseApi.current != nullptr ? g_clauseApi.current() : nullptr;
    target.modId =
        attribution != nullptr && attribution->modId != nullptr ? attribution->modId : "?";
    if (attribution == nullptr) {
        Log(2, "event '%s' (mod '%s') fired outside a body call - no fire", name, target.modId);
        return false;
    }

    // The caller's context is what the carry clones. It is the same accessor SaveAsTarget and
    // Target use, so all three agree on which chain the body is running in.
    void* live = ScopeLinkContext();
    if (live == nullptr) {
        Log(2, "event '%s' (mod '%s') fired outside a body call - no fire", name, target.modId);
        return false;
    }
    if (!g_scopeLinkWired) {
        Log(2, "event '%s' (mod '%s') fired, but the scope engine is unavailable in this load - "
               "the receiver cannot carry - no fire",
            name, target.modId);
        return false;
    }
    void* liveVtable = nullptr;
    if (!ScopeLinkReadVtable(live, &liveVtable) || liveVtable != g_scopeLink.contextVtable) {
        Log(2, "event '%s' (mod '%s'): the current context is not the class a fire's carry is "
               "built for - no fire",
            name, target.modId);
        return false;
    }

    if (character == nullptr) {
        Log(2, "event '%s' (mod '%s') fired on an empty character handle - no fire", name,
            target.modId);
        return false;
    }
    // The receiver is the body's scope for anything the engine reads from the context
    // (0x1406CE130#L113), so the engine's own validity bit decides who may receive one.
    if (!ScopeLinkCharacterAlive(character)) {
        Log(2, "event '%s' (mod '%s') fired on a handle that is not a live character (%p) - no "
               "fire",
            name, target.modId, character);
        return false;
    }

    void* manager = EventManager();
    if (manager == nullptr) {
        Log(2, "event '%s' (mod '%s'): the event manager is unavailable - no fire", name,
            target.modId);
        return false;
    }

    // The table is what a script reference means; the records only cover a name no parse had.
    std::int32_t id = 0;
    if (!EventIdFromName(manager, name, id)) {
        EventRecord* named = FindEvent(name);
        if (named == nullptr) {
            Log(2, "event '%s' (mod '%s'): no event answers that name - it is in neither the "
                   "engine's id table nor this Api's records - one line, no fire",
                name, target.modId);
            return false;
        }
        id = named->id;
    }

    void* object = g_eventLookup(manager, id);
    if (object == nullptr) {
        Log(2, "event '%s' (mod '%s'): id %d does not resolve through the engine lookup - no "
               "fire",
            name, target.modId, id);
        return false;
    }
    auto* bytes = static_cast<unsigned char*>(object);
    if (*reinterpret_cast<std::int32_t*>(bytes + kEventTypeOffset) != kEventType ||
        *reinterpret_cast<std::int32_t*>(bytes + kEventIdOffset) != id) {
        Log(2, "event '%s' (mod '%s'): id %d resolved to the wrong object - no fire", name,
            target.modId, id);
        return false;
    }

    // The one kind whose class asserts a province instead of a character; that arm is not shipped, so
    // it refuses here rather than run through a class that is not its own.
    if (*reinterpret_cast<const std::int32_t*>(bytes + kEventKindOffset) == kEventKindProvince) {
        Log(2, "event '%s' (mod '%s') is a province_event: this is the character fire arm, and "
               "no province arm is shipped - no fire",
            name, target.modId);
        return false;
    }

    target.id = id;
    target.object = object;
    target.context = live;
    target.manager = manager;
    return true;
}

namespace {

// The fire arm takes the scope from context+0x48 and compares it to nothing (0x1406CE130#L113),
// so the receiver rides a shallow clone of the calling context - the carry SaveAsTarget uses. The
// window deep-clones that clone (0x1406EAA00#L434) and copies the root's table onto its chain
// (0x1406D3F90#L54-L87), so a name saved before the fire still reads in the body and the clone is
// dropped when the fire call returns.
struct FireCarry {
    alignas(16) unsigned char bytes[kScopeContextSize] = {};
    bool live = false;
    ~FireCarry() {
        if (live) ScopeLinkDropScopeCarry(bytes);
    }
};

// 0x1405A0970#L93-L95: every execute steps the context's +0xC8 word twice through the MSVC
// LCG before choosing an arm. The 30-bit value from those two states seeds a local clone, and
// the clone ctor overwrites +0xC8/+0xCC/+0xD0 from the source's +0xD0 (0x1406D5510#L102-L106),
// so only the advance is visible on the caller's context. 0x1405A0970#L193-L199: a delayed
// fire with a non-zero window steps it twice more and adds draw % window to the delay.
bool DrawContextRandom(void* context, int& draw) noexcept {
    draw = 0;
    if (context == nullptr) return false;
    __try {
        auto* state = reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(context) +
                                                       ck2net::kEffectContextRandomOffset);
        const std::uint32_t first = *state * 0x343fdu + 0x269ec3u;
        const std::uint32_t second = first * 0x343fdu + 0x269ec3u;
        *state = second;
        draw = static_cast<int>(((second >> 16) & 0x7fffu) * 0x8000u +
                                ((first >> 16) & 0x7fffu));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool BuildFireCarry(const FireTarget& target, void* character, const char* name,
                    FireCarry& carry, void* from) {
    if (!ScopeLinkCarryScope(carry.bytes, target.context, character)) {
        Log(2, "event '%s' (mod '%s') refused: the calling context could not be carried into %p "
               "(the clone or the character setter faulted) - no fire",
            name, target.modId, character);
        return false;
    }
    // The clone is ours from here on, including a chain build that faults half-way: the carry's
    // destructor is what drops it.
    carry.live = true;
#if defined(CK2NET_TEST_SEAMS)
    ++g_testScopeCarries;
#endif
    // The context a script fire hands the arm: ROOT and PREV are the new event, FROM the firing
    // body's base scope (or the caller's explicit slot). Built like 0x1405A0970#L132-L151.
    if (!ScopeLinkBuildEventChain(carry.bytes, target.context, from)) {
        Log(2, "event '%s' (mod '%s') refused: the fired event's scope chain could not be built "
               "from %p - no fire",
            name, target.modId, character);
        return false;
    }
    return true;
}

}  // namespace

unsigned char FireEventNow(const char* name, void* character, void* from) {
    if (g_eventFireDepth >= kMaxEventFireDepth) {
        const Ck2NetClauseAttribution* attribution =
            g_clauseApi.current != nullptr ? g_clauseApi.current() : nullptr;
        const char* modId =
            attribution != nullptr && attribution->modId != nullptr ? attribution->modId : "?";
        Log(2, "event '%s' (mod '%s') refused: fire depth %d reached - an option effect is "
               "firing its own event",
            name != nullptr ? name : "?", modId, kMaxEventFireDepth);
        return 0;
    }
    FireTarget target;
    if (!ResolveFireTarget(name, character, target)) return 0;
    if (from != nullptr && !ScopeLinkCharacterAlive(from)) {
        Log(2, "event '%s' (mod '%s') refused: the FROM slot was set to a handle that is not a "
               "live character (%p) - no fire",
            name, target.modId, from);
        return 0;
    }

    FireCarry carry;
    if (!BuildFireCarry(target, character, name, carry, from)) return 0;
    // The entry advance belongs to every execute, not just the delayed arm: the immediate arm
    // takes the same two steps on the calling context before it fires (0x1405A0970#L93-L95).
    int ignoredDraw = 0;
    DrawContextRandom(target.context, ignoredDraw);
    {
        FireDepthGuard depth(g_eventFireDepth);
        g_eventFire(target.manager, target.object, carry.bytes, 1, nullptr, 0, 0);
    }
    Log(0, "fired event '%s' (mod '%s', id %d) in character scope %p%s", name, target.modId,
        target.id, character, from != nullptr ? " with an explicit FROM slot" : "");
    return 1;
}

namespace {

enum ConsoleFireStatus : unsigned char {
    kConsoleFireFired = 0,
    kConsoleFireLauncher = 1,
    kConsoleFireMainMenu = 2,
    kConsoleFirePhaseUnknown = 3,
    kConsoleFireNoEvent = 4,
    kConsoleFireNoPlayer = 5,
    kConsoleFireEngine = 6,
    kConsoleFireKind = 7,
    kConsoleFireFault = 8,
    kConsoleFireNoCharacter = 9,
    kConsoleFireInvalidRequest = 10,
};

// The console `event` command's context (0x1403D00E0#L212-L288) is a fresh 0x108 stack context:
// the context class vtable at +0, the default singletons at +0x20/+0x28/+0x48/+0x50/+0x58/+0x60/
// +0xa0 as the engine's initialiser writes them (0x1406D5250#L15-L31), ROOT/FROM/PREV at
// +0xb0/+0xb8/+0xc0 pointing at itself, the context LCG seed at +0xc8/+0xcc/+0xd0 and the
// one-word flag at +0xd4. The receiver is then set through the engine's character setter
// (0x1400EBA10, which clears through 0x1406D5400 and bumps the receiver's refcount).
constexpr std::int32_t kConsoleContextKindToken = 0x18e;
constexpr std::uint16_t kConsoleContextFlagWord = 1;

bool ReadPointerCell(void* cell, void*& value) {
    value = nullptr;
    if (cell == nullptr) return false;
    __try {
        value = *static_cast<void**>(cell);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadPlayerId(void* character, std::int32_t& id) {
    id = 0;
    if (character == nullptr) return false;
    __try {
        id = *reinterpret_cast<std::int32_t*>(static_cast<unsigned char*>(character) +
                                              ck2net::kCharacterIdOffset);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void BuildConsoleContext(unsigned char* bytes, void* contextVtable, void* nullCharacter,
                         void* field58, void* field20, void* field28, void* fieldA0,
                         std::int32_t seed) {
    std::memset(bytes, 0, kScopeContextSize);
    *reinterpret_cast<void**>(bytes + 0x00) = contextVtable;
    *reinterpret_cast<std::int32_t*>(bytes + 0x08) = kConsoleContextKindToken;
    *reinterpret_cast<void**>(bytes + 0x10) = nullptr;
    *reinterpret_cast<std::int64_t*>(bytes + 0x18) = -1;
    *reinterpret_cast<void**>(bytes + 0x20) = field20;
    *reinterpret_cast<void**>(bytes + 0x28) = field28;
    *reinterpret_cast<std::int64_t*>(bytes + 0x30) = -1;
    *reinterpret_cast<std::int64_t*>(bytes + 0x38) = -1;
    *reinterpret_cast<std::int32_t*>(bytes + 0x40) = -1;
    *reinterpret_cast<void**>(bytes + 0x48) = nullCharacter;
    *reinterpret_cast<void**>(bytes + 0x50) = nullCharacter;
    *reinterpret_cast<void**>(bytes + 0x58) = field58;
    *reinterpret_cast<void**>(bytes + 0x60) = field58;
    *reinterpret_cast<void**>(bytes + 0xa0) = fieldA0;
    *reinterpret_cast<void**>(bytes + 0xb0) = bytes;
    *reinterpret_cast<void**>(bytes + 0xb8) = bytes;
    *reinterpret_cast<void**>(bytes + 0xc0) = bytes;
    *reinterpret_cast<std::int32_t*>(bytes + 0xc8) = seed;
    *reinterpret_cast<std::int32_t*>(bytes + 0xcc) = seed;
    *reinterpret_cast<std::int32_t*>(bytes + 0xd0) = seed;
    *reinterpret_cast<std::uint16_t*>(bytes + 0xd4) = kConsoleContextFlagWord;
}

// CEvent::Fire's 5th argument is the caller's human record (0x1403D00E0#L337); the console
// passes the local human record, the script event-effect arm passes null (0x1405A0970#L189).
bool CallEngineFire(void* manager, void* event, void* context, void* humanRecord) {
    __try {
        g_eventFire(manager, event, context, 1, humanRecord, 0, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// 0x14078E890(world): the local human record the console window hands its command context.
void* CallHumanRecordLocal(void* fn, void* world) noexcept {
    void* record = nullptr;
    __try {
        record = reinterpret_cast<void*(__cdecl*)(void*)>(fn)(world);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        record = nullptr;
    }
    return record;
}

std::uint32_t g_sessionFireCount = 0;

}  // namespace

namespace {

enum FireCharacterLookup : unsigned char {
    kFireCharacterFound = 0,
    kFireCharacterMissing = 1,
    kFireCharacterFault = 2,
};

// The console's second event argument: id -> live character through the engine object table
// lookup 0x1406E8480 (kind 0x42). A missing lookup or a fault fails closed as engine unavailable;
// a result without the character validity bit (+0x1e9 & 2) is no live character.
FireCharacterLookup LookupCharacterForFire(int id, void*& receiver) noexcept {
    receiver = nullptr;
    if (id <= 0 || ck2net::character_host::g_engine.characterById == nullptr)
        return kFireCharacterFault;
    alignas(16) unsigned char request[0x108] = {};
    const std::int32_t wanted = id;
    std::memcpy(request, &wanted, sizeof(wanted));
    auto resolve = reinterpret_cast<void* (__cdecl*)(void*, void*, char)>(
        ck2net::character_host::g_engine.characterById);
    void* object = nullptr;
    __try {
        object = resolve(request, nullptr, 0);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return kFireCharacterFault;
    }
    if (object == nullptr) return kFireCharacterFault;
    if (!ScopeLinkCharacterAlive(object)) return kFireCharacterMissing;
    receiver = object;
    return kFireCharacterFound;
}

// CEvent::Fire's 5th argument by controller mode; the values are the ABI word's controller codes.
enum FireController : int {
    kFireControllerAuto = 0,
    kFireControllerPlayer = 1,
    kFireControllerAi = 2,
};

// The engine's own console `event` path (0x1403D00E0#L183-L337): resolve the id through the
// namespace table and the id lookup the console walks (0x1406CEF20#L22-L67, 0x1406CF1B0), then
// call CEvent::Fire 0x1406CE130 synchronously (param_4 = run immediate 1) with the receiver
// character at context+0x48 (0x1406CE130#L113; #L283 compares the scope with world+0x3f0 to
// recognise the player's own fire). characterId 0 is the active player (world+0x3f0); a positive
// id is the console's second argument, resolved through the engine by-id lookup (0x1406E8480,
// kind 0x42) and set with the same engine character setter, so the event's scope is that
// character. controller picks the 5th argument: player passes the local human record
// (0x14078E890, the console shape: a visible event on a non-active target opens its window; fail
// closed when it cannot be read; hidden events still take the engine's AI gate first,
// 0x1406CE130#L166-L169), while auto and ai pass null (the script shape: the receiver's
// human-control bit selects the AI arm or the window). The pump job carries no body attribution,
// so this builds the console's clean context itself instead of going through ResolveFireTarget.
unsigned char FireEventForNamedTarget(const char* name, int characterId, int controller,
                                      int* outEventId, int* outCharacterId) {
    if (outEventId != nullptr) *outEventId = 0;
    if (outCharacterId != nullptr) *outCharacterId = 0;

    void* player = nullptr;
    void* world = nullptr;
    const int phase = ck2net::SessionPlayerRead(&player, &world);
    if (phase == 1) return kConsoleFireLauncher;
    if (phase == 2) return kConsoleFireMainMenu;
    if (phase != 3) return kConsoleFirePhaseUnknown;

    const char* label = name != nullptr && name[0] != '\0' ? name : "?";
    if (controller < kFireControllerAuto || controller > kFireControllerAi) {
        Log(1, "event fire '%s': controller %d is not auto/player/ai - 400", label, controller);
        return kConsoleFireInvalidRequest;
    }
    if (characterId < 0) {
        Log(1, "event fire '%s': character id %d is negative - 400", label, characterId);
        return kConsoleFireInvalidRequest;
    }
    void* receiver = nullptr;
    if (characterId == 0) {
        if (player == nullptr || !ScopeLinkCharacterAlive(player)) return kConsoleFireNoPlayer;
        receiver = player;
    } else {
        const FireCharacterLookup lookup = LookupCharacterForFire(characterId, receiver);
        if (lookup == kFireCharacterFault) {
            Log(2, "event fire '%s' refused: the by-id character lookup is not wired or faulted",
                label);
            return kConsoleFireEngine;
        }
        if (lookup == kFireCharacterMissing) {
            Log(1, "event fire '%s': no live character with id %d - 404", label, characterId);
            return kConsoleFireNoCharacter;
        }
    }
    std::int32_t receiverId = 0;
    if (!ReadPlayerId(receiver, receiverId)) {
        Log(2, "event fire '%s' refused: the receiver character id could not be read", label);
        return characterId == 0 ? kConsoleFireNoPlayer : kConsoleFireEngine;
    }
    if (!g_eventWired || g_eventFire == nullptr || g_eventLookup == nullptr ||
        g_eventNamespaceFind == nullptr) {
        Log(2, "event fire '%s' refused: the event engine is not wired in this load", label);
        return kConsoleFireEngine;
    }
    void* manager = EventManager();
    if (manager == nullptr) {
        Log(2, "event fire '%s' refused: the event manager is unavailable", label);
        return kConsoleFireEngine;
    }
    if (name == nullptr || name[0] == '\0') {
        Log(1, "event fire '?': no event answers that namespace and id - 404");
        return kConsoleFireNoEvent;
    }

    std::int32_t id = 0;
    void* object = nullptr;
    if (EventIdFromName(manager, name, id)) object = g_eventLookup(manager, id);
    if (object == nullptr) {
        Log(1, "event fire '%s': no event answers that namespace and id - 404", label);
        return kConsoleFireNoEvent;
    }
    auto* bytes = static_cast<unsigned char*>(object);
    if (*reinterpret_cast<std::int32_t*>(bytes + kEventTypeOffset) != kEventType ||
        *reinterpret_cast<std::int32_t*>(bytes + kEventIdOffset) != id) {
        Log(1, "event fire '%s': id %d resolved to the wrong object - 404", label, id);
        return kConsoleFireNoEvent;
    }
    if (*reinterpret_cast<const std::int32_t*>(bytes + kEventKindOffset) == kEventKindProvince) {
        Log(1, "event fire '%s': it is a province_event and this fire uses the character scope "
               "- 409",
            label);
        return kConsoleFireKind;
    }
    if (!g_scopeLinkWired || g_scopeLink.contextVtable == nullptr ||
        g_scopeLink.setCharacter == nullptr || g_scopeLink.destroyContext == nullptr) {
        Log(2, "event fire '%s' refused: the scope engine is unavailable in this load", label);
        return kConsoleFireEngine;
    }

    // Player is the console shape: the 5th argument is the local human record, which the window
    // arm needs to accept a non-active receiver (0x1406CE130#L279-L282, #L299-L303). Auto and ai
    // pass null (the script shape), so the engine's human-control gate decides: an AI receiver
    // takes the AI arm, the active player gets its window. No parameter of CEvent::Fire forces the
    // AI arm for a human-controlled receiver - the gate at 0x1406CE130#L166-L169 tests the
    // receiver's human-control bit before the 5th argument and param_6 only early-exits a
    // non-human receiver (#L150-L151) - so ai behaves as auto for a human-controlled receiver.
    void* humanRecord = nullptr;
    if (controller == kFireControllerPlayer) {
        void* recordLocal = ck2net::character_host::g_engine.humanRecordLocal;
        if (recordLocal == nullptr) {
            Log(2, "event fire '%s' refused: the local human record reader is not wired in this "
                   "load - 503",
                label);
            return kConsoleFireEngine;
        }
        humanRecord = CallHumanRecordLocal(recordLocal, world);
        if (humanRecord == nullptr) {
            Log(2, "event fire '%s' refused: the local human record is unavailable - 503", label);
            return kConsoleFireEngine;
        }
    }

    void* nullCharacter = nullptr;
    void* field58 = nullptr;
    void* field20 = nullptr;
    void* field28 = nullptr;
    void* fieldA0 = nullptr;
    if (!ReadPointerCell(g_scopeLink.nullCharacterCell, nullCharacter) ||
        !ReadPointerCell(g_scopeLink.contextField58Cell, field58) ||
        !ReadPointerCell(g_scopeLink.contextField20Cell, field20) ||
        !ReadPointerCell(g_scopeLink.contextField28Cell, field28) ||
        !ReadPointerCell(g_scopeLink.contextFieldA0Cell, fieldA0) || nullCharacter == nullptr ||
        field58 == nullptr || field20 == nullptr || field28 == nullptr || field58 == nullptr ||
        fieldA0 == nullptr) {
        Log(2, "event fire '%s' refused: an evaluation-context default cell did not resolve or "
               "is null",
            label);
        return kConsoleFireEngine;
    }

    // The console seeds the context LCG from the engine's random source (0x1403D00E0#L203,
    // #L229-L238); that global is not in CK2AL, so the seed varies per fire from a counter mixed
    // with the world date word (world+0x34c, 0x140362B00#L103-L110).
    std::uint32_t dateWord = 0;
    if (world != nullptr) {
        __try {
            dateWord = *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(world) +
                                                          ck2net::kWorldDateOffset);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            dateWord = 0;
        }
    }
    ++g_sessionFireCount;
    const std::int32_t seed = static_cast<std::int32_t>(
        dateWord + 0x9e3779b9u * g_sessionFireCount);

    alignas(16) unsigned char context[kScopeContextSize] = {};
    BuildConsoleContext(context, g_scopeLink.contextVtable, nullCharacter, field58, field20,
                        field28, fieldA0, seed);
    if (!ScopeLinkSetScopeCharacter(context, receiver)) {
        ScopeLinkDestroyContext(context);
        Log(2, "event fire '%s' refused: the receiver character could not be set on the context",
            label);
        return kConsoleFireFault;
    }
    const bool fired = CallEngineFire(manager, object, context, humanRecord);
#if defined(CK2NET_TEST_SEAMS)
    ++g_testSessionFireContexts;
#endif
    ScopeLinkDestroyContext(context);
    if (!fired) {
        Log(2, "event fire '%s': the engine fire path faulted", label);
        return kConsoleFireFault;
    }
    if (outEventId != nullptr) *outEventId = id;
    if (outCharacterId != nullptr) *outCharacterId = receiverId;
    if (characterId == 0) {
        Log(0, "event fire '%s' (id %d): fired CEvent::Fire synchronously for player character %d",
            label, id, receiverId);
    } else {
        Log(0, "event fire '%s' (id %d): fired CEvent::Fire synchronously for character %d",
            label, id, receiverId);
    }
    return kConsoleFireFired;
}

}  // namespace

unsigned char __cdecl FireEventForPlayer(const char* name, int* outEventId, int* outCharacterId) {
    return FireEventForNamedTarget(name, 0, kFireControllerAuto, outEventId, outCharacterId);
}

unsigned char __cdecl FireEventForCharacter(const char* name, int characterId, int* outEventId,
                                            int* outCharacterId) {
    return FireEventForNamedTarget(
        name, characterId, characterId > 0 ? kFireControllerPlayer : kFireControllerAuto,
        outEventId, outCharacterId);
}

unsigned char __cdecl FireEventWithController(const char* name, int characterId, int controller,
                                              int* outEventId, int* outCharacterId) {
    return FireEventForNamedTarget(name, characterId, controller, outEventId, outCharacterId);
}

bool BuildRouteContext(unsigned char* bytes, void* character, int seed) noexcept {
    if (bytes == nullptr || character == nullptr) return false;
    if (!g_scopeLinkWired || g_scopeLink.contextVtable == nullptr ||
        g_scopeLink.setCharacter == nullptr || g_scopeLink.destroyContext == nullptr) {
        return false;
    }
    void* nullCharacter = nullptr;
    void* field58 = nullptr;
    void* field20 = nullptr;
    void* field28 = nullptr;
    void* fieldA0 = nullptr;
    if (!ReadPointerCell(g_scopeLink.nullCharacterCell, nullCharacter) ||
        !ReadPointerCell(g_scopeLink.contextField58Cell, field58) ||
        !ReadPointerCell(g_scopeLink.contextField20Cell, field20) ||
        !ReadPointerCell(g_scopeLink.contextField28Cell, field28) ||
        !ReadPointerCell(g_scopeLink.contextFieldA0Cell, fieldA0) || nullCharacter == nullptr ||
        field58 == nullptr || field20 == nullptr || field28 == nullptr || fieldA0 == nullptr) {
        return false;
    }
    BuildConsoleContext(bytes, g_scopeLink.contextVtable, nullCharacter, field58, field20,
                        field28, fieldA0, seed);
    if (!ScopeLinkSetScopeCharacter(bytes, character)) {
        ScopeLinkDestroyContext(bytes);
        return false;
    }
    return true;
}

unsigned char __cdecl TableFireEvent(const char* name, void* character) {
    return FireEventNow(name, character, nullptr);
}

unsigned char __cdecl TableFireEventFrom(const char* name, void* character, void* from) {
    if (from == nullptr) {
        Log(2, "event '%s' fired with an empty FROM slot - no fire", name != nullptr ? name : "?");
        return 0;
    }
    return FireEventNow(name, character, from);
}

// A delay below 1 fires now; a non-zero window adds a draw in 0..window-1 (0x1405A0970#L172-L202).
unsigned char __cdecl TableFireEventDelayed(const char* name, void* character, int days,
                                            int random) {
    if (days < 0) {
        Log(2, "event '%s' refused: delay %d is negative - not a fire",
            name != nullptr ? name : "?", days);
        return 0;
    }
    if (random < 0) {
        Log(2, "event '%s' refused: random window %d is negative - not a fire",
            name != nullptr ? name : "?", random);
        return 0;
    }

    FireTarget target;
    if (!ResolveFireTarget(name, character, target)) return 0;

    if (days == 0) {
        if (g_eventFireDepth >= kMaxEventFireDepth) {
            Log(2, "event '%s' (mod '%s') refused: fire depth %d reached - an option effect "
                   "is firing its own event",
                name, target.modId, kMaxEventFireDepth);
            return 0;
        }
        FireCarry carry;
        if (!BuildFireCarry(target, character, name, carry, nullptr)) return 0;
        int ignoredDraw = 0;
        DrawContextRandom(target.context, ignoredDraw);
        FireDepthGuard depth(g_eventFireDepth);
        g_eventFire(target.manager, target.object, carry.bytes, 1, nullptr, 0, 0);
        Log(0, "fired event '%s' (mod '%s', id %d) in character scope %p (delay 0)", name,
            target.modId, target.id, character);
        return 1;
    }

    if (g_eventSchedule == nullptr) {
        Log(2, "event '%s' (mod '%s') refused: the delayed event queue did not resolve in "
               "this load",
            name, target.modId);
        return 0;
    }
    // 0x1405A0970#L193-L199: the window draws from the context's +0xC8 LCG after the entry
    // advance at #L93-L95, not from me.Random (which stays the host's splitmix64 stream).
    int entryDraw = 0;
    DrawContextRandom(target.context, entryDraw);
    int delay = days;
    if (random > 0) {
        int draw = 0;
        if (DrawContextRandom(target.context, draw)) delay = days + draw % random;
    }
    // The queue's record ctor clones the context, so the carry only has to outlive this call.
    FireCarry carry;
    if (!BuildFireCarry(target, character, name, carry, nullptr)) return 0;
#if defined(CK2NET_TEST_SEAMS)
    if (g_testScheduledFireCount < kMaxTestScheduledFires) {
        TestScheduledFire& record = g_testScheduledFires[g_testScheduledFireCount++];
        record.days = days;
        record.random = random;
        record.delay = delay;
    }
#endif
    g_eventSchedule(character, target.object, carry.bytes, delay);
    Log(0, "scheduled event '%s' (mod '%s', id %d) in %d day(s) (days %d, random %d) in "
           "character scope %p",
        name, target.modId, target.id, delay, days, random, character);
    return 1;
}

// A 0x70-byte entry per name: province id +0x10, character +0x18, title +0x38 (0x1406D58B0#L41-L110).
// The handle names the subject to save, not the body's own scope; its kind picks the payload slot
// the arm reads. An object that is not live is refused here because the arm falls through to the
// next branch - a dead character stores a title instead (0x1406D58B0#L88).
unsigned char __cdecl TableSaveEventTarget(void* object, const char* name, int kind) {
    if (name == nullptr) {
        Log(2, "SaveAsTarget refused: no name");
        return 0;
    }
    const char* problem = ck2net::KeyTextProblem(name);
    if (problem != nullptr) {
        char readable[96] = {};
        const std::size_t length = std::strlen(name);
        std::memcpy(readable, name, length < sizeof(readable) - 1 ? length : sizeof(readable) - 1);
        Log(2, "SaveAsTarget('%s') refused: the name %s - nothing is interned or saved",
            readable, problem);
        return 0;
    }
    if (kind != ck2net::kKindCharacter && kind != ck2net::kKindTitle &&
        kind != ck2net::kKindProvince) {
        Log(2, "SaveAsTarget('%s') refused: kind %d is not a character, a title or a province - "
               "nothing is saved",
            name, kind);
        return 0;
    }
    if (!g_scopeLinkWired) {
        Log(2, "SaveAsTarget('%s') refused: the scope engine is unavailable in this load - "
               "nothing is saved",
            name);
        return 0;
    }
    if (g_eventTargetSave == nullptr) {
        Log(2, "SaveAsTarget('%s') refused: the event-target save arm did not resolve in "
               "this load - nothing is saved",
            name);
        return 0;
    }
    void* live = ScopeLinkContext();
    if (live == nullptr) {
        Log(2, "SaveAsTarget('%s') refused: no evaluation context - call it inside a body",
            name);
        return 0;
    }
    void* liveVtable = nullptr;
    if (!ScopeLinkReadVtable(live, &liveVtable) || liveVtable != g_scopeLink.contextVtable) {
        Log(2, "SaveAsTarget('%s') refused: the current context is not the class this entry "
               "was built for - nothing is saved",
            name);
        return 0;
    }
    void* payload = object;
    const char* kindName = "character";
    if (kind == ck2net::kKindCharacter) {
        if (!ScopeLinkCharacterAlive(object)) {
            Log(2, "SaveAsTarget('%s') refused: the handle is not a live character (%p) - "
                   "nothing is saved",
                name, object);
            return 0;
        }
    } else if (kind == ck2net::kKindTitle) {
        payload = ck2net::CharacterTitleTargetObject(object);
        if (payload == nullptr) {
            Log(2, "SaveAsTarget('%s') refused: the handle is not a live title (%p) - nothing "
                   "is saved",
                name, object);
            return 0;
        }
        kindName = "title";
    } else {
        if (!ck2net::CharacterIsValidScope(object, ck2net::kScopeValidityProvince)) {
            Log(2, "SaveAsTarget('%s') refused: the handle is not a live province (%p) - "
                   "nothing is saved",
                name, object);
            return 0;
        }
        kindName = "province";
    }
    const int nameIndex = ck2net::InternBareName(name);
    if (nameIndex == -1) {
        Log(2, "SaveAsTarget('%s') refused: the engine's name table did not resolve or faulted "
               "- nothing is saved",
            name);
        return 0;
    }
    if (!ScopeLinkCallSave(live, payload, kind, nameIndex)) {
        Log(2, "SaveAsTarget('%s') refused: the scratch scope or the save arm faulted - "
               "nothing is saved",
            name);
        return 0;
    }
    Log(0, "saved %s %p as event target '%s' (name id %d)", kindName, payload, name,
        nameIndex);
    return 1;
}

// The receiver is not consulted: the resolver is handed the context and the name only
// (0x1406DB670#L2039), so a read from a handle that is not the call's own scope answers the same
// target. The kind is the slot the reader filled; a kind the caller did not ask for is the empty
// handle and no line, which is what script answers. The lines are for an unresolvable name
// (#L2126-L2136) and an engine fault, the only signal an offset broke. The `character` parameter
// stays for the table's shape.
void* __cdecl TableResolveEventTarget(void*, const char* name, int* outKind) {
    if (outKind != nullptr) *outKind = 0;
    if (name == nullptr || name[0] == '\0') return nullptr;
    const char* problem = ck2net::KeyTextProblem(name);
    if (problem != nullptr) {
        char readable[96] = {};
        const std::size_t length = std::strlen(name);
        std::memcpy(readable, name, length < sizeof(readable) - 1 ? length : sizeof(readable) - 1);
        Log(2, "Target('%s') refused: the name %s - answering the empty handle", readable,
            problem);
        return nullptr;
    }
// A read must not intern: the intern inserts on a miss, which is the writer's job.
    const int nameIndex = ck2net::ProbeBareName(name);
    if (nameIndex == -1) {
        if (ReportScopeLinkKey(name)) {
            Log(2, "Target('%s'): no event target is saved under that name - empty handle "
                   "(the engine answers `Undefined event target`)",
                name);
        }
        return nullptr;
    }
    if (!g_scopeLinkWired) {
        Log(2, "Target('%s') refused: the scope engine is unavailable in this load - empty "
               "handle",
            name);
        return nullptr;
    }
    void* live = ScopeLinkContext();
    if (live == nullptr) {
        Log(2, "Target('%s') refused: no evaluation context - call it inside a body", name);
        return nullptr;
    }
    void* liveVtable = nullptr;
    if (!ScopeLinkReadVtable(live, &liveVtable) || liveVtable != g_scopeLink.contextVtable) {
        Log(2, "Target('%s') refused: the current context is not the class this entry was "
               "built for - empty handle",
            name);
        return nullptr;
    }

    void* object = nullptr;
    int kind = 0;
    bool faulted = false;
    if (ScopeLinkCallEventTarget(nameIndex, &object, &kind, &faulted) != 1) {
        if (faulted) {
            Log(2, "Target('%s'): an engine call faulted - answered like a target that is not "
                   "there",
                name);
        }
        return nullptr;
    }
    if (outKind != nullptr) *outKind = kind;
    return object;
}

// TableAddActionEvent(actionName, eventName): appends the resolved event object to the action's
// own events list (COnAction+0x60). COnAction::Fire walks that vector in order and gates each
// entry on the event's own trigger at +0xF8 (0x1408AD280#L23-L35 -> FUN_1406C7590 ->
// FUN_1406C7BD0); CEvent::Fire 0x1406CE130, the arm FireEvent calls, does not. A ported
// on_action entry therefore goes here, not through a listener body.
unsigned char __cdecl TableAddActionEvent(const char* actionName, const char* eventName) {
    if (actionName == nullptr || actionName[0] == '\0' || eventName == nullptr ||
        eventName[0] == '\0') {
        Log(2, "AddActionEvent refused: an action name and an event name are both required");
        return 0;
    }
    const char* actionMod = g_currentMod[0] != '\0' ? g_currentMod : "?";
    NoteContentDeclared(actionMod, "on_actions", actionName);
    // No silent success: without the engine's push_back nothing can be appended.
    if (g_pushBack == nullptr) {
        Log(2, "AddActionEvent('%s', '%s'): the engine's vector push_back did not resolve in this "
               "load - not added",
            actionName, eventName);
        return 0;
    }
    void* manager = EventManager();
    if (manager == nullptr || g_eventLookup == nullptr) {
        Log(2, "AddActionEvent('%s', '%s'): the event manager is unavailable - not added",
            actionName, eventName);
        return 0;
    }

    std::int32_t id = 0;
    void* object = nullptr;
    if (EventIdFromName(manager, eventName, id)) {
        object = g_eventLookup(manager, id);
    } else {
        EventRecord* named = FindEvent(eventName);
        if (named != nullptr) {
            id = named->id;
            object = g_eventLookup(manager, id);
        }
    }
    if (object == nullptr) {
        Log(2, "AddActionEvent('%s', '%s'): no event answers that name - not added",
            actionName, eventName);
        return 0;
    }
    // The same shape check FireEvent makes before it hands the object to the engine.
    auto* bytes = static_cast<unsigned char*>(object);
    if (*reinterpret_cast<std::int32_t*>(bytes + kEventTypeOffset) != kEventType ||
        *reinterpret_cast<std::int32_t*>(bytes + kEventIdOffset) != id) {
        Log(2, "AddActionEvent('%s', '%s'): id %d resolved to the wrong object - not added",
            actionName, eventName, id);
        return 0;
    }
    // A province_event is not refused here: a province-scoped on_action may list one.
    if (!g_actionWired) {
        Log(2, "AddActionEvent('%s'): the on_action engine is not wired in this load - not added",
            actionName);
        return 0;
    }

    if (!Ck2NetAction_AddEvent(actionName, object)) return 0;
    NoteContentApplied(actionMod, "on_actions", actionName);
    Log(0, "action '%s' fires event '%s' from its own list", actionName, eventName);
    return 1;
}

}  // namespace ck2net_internal
