#include "ck2net_internal.h"

namespace ck2net_internal {


// 1 resolved, 0 a link that did not resolve, -1 not a navigation key (or its arm writes no ABI slot).

constexpr std::size_t kScopeKindTokenOffset = 0x08;      // 0x18e = none
constexpr std::size_t kScopeProvinceMarkerOffset = 0x10; // 1 = +0x14 holds a province id
constexpr std::size_t kScopeProvinceIdOffset = 0x14;
constexpr std::size_t kScopeBloodlineIdOffset = 0x34;
constexpr std::size_t kScopeCharacterOffset = 0x48;
constexpr std::size_t kScopeObjectOffset = 0x60;
// The evaluation context's chain: root, event-chain caller, previous scope (empty when they point at
// the context itself), and the child contexts a clone owns (0x1406D3F90, 0x1406D3BC0#L41-L47).
constexpr std::size_t kScopeRootOffset = 0xb0;
constexpr std::size_t kScopeFromOffset = 0xb8;
constexpr std::size_t kScopePrevOffset = 0xc0;
constexpr std::size_t kScopeOwnedFromOffset = 0xf8;
// The CTitle's reference count the save arm and the context destructor both touch
// (0x1406D58B0#L98-L101, 0x1406D3BC0#L41-L47: the +0x60 release at +0x948).
constexpr std::size_t kScopeTitleRefOffset = 0x948;
constexpr std::size_t kScopeLinkResultOffset = 0xd4;     // 0 = the link failed
constexpr std::int32_t kScopeKindTokenNone = 0x18e;
constexpr std::size_t kScopeValueSize = 0x50;
// The value record (0x1406DB290): word text at +8, token id at +4; an event_target word puts the name id at +0x28 and sets bit 0 at +0x48.
constexpr std::size_t kScopeValueTargetIndex = 0x28 / sizeof(std::int32_t);
constexpr std::size_t kScopeValueEventTargetFlag = 0x48;
constexpr unsigned char kScopeValueEventTarget = 0x01;
// The clone (FUN_1406D5510) writes +8.. and never +0: the caller writes the destination's vtable first.
constexpr std::size_t kScopeValueIdIndex = 1;  // int32 index: byte offset 4


bool ReportScopeLinkRow(int row, unsigned reason) {
    if (row < 0 || row >= ck2net::kScopeLinkRowCount) return false;
    if ((g_scopeLinkReported[row] & reason) != 0) return false;
    g_scopeLinkReported[row] |= reason;
    return true;
}

bool ReportScopeLinkKey(const char* key) {
    std::uint64_t hash = 1469598103934665603ull;
    for (const char* cursor = key; *cursor != '\0'; ++cursor) {
        hash ^= static_cast<unsigned char>(*cursor);
        hash *= 1099511628211ull;
    }
    for (int index = 0; index < g_scopeLinkUnknownCount; ++index) {
        if (g_scopeLinkUnknown[index] == hash) return false;
    }
    if (g_scopeLinkUnknownCount < 16) {
        g_scopeLinkUnknown[g_scopeLinkUnknownCount++] = hash;
    }
    return true;
}

// The generated table is sorted by key: binary search relies on it.
const ck2net::ScopeLinkRow* FindScopeLinkRow(const char* key) {
    int low = 0;
    int high = ck2net::kScopeLinkRowCount - 1;
    while (low <= high) {
        const int middle = low + (high - low) / 2;
        const int order = std::strcmp(key, ck2net::kScopeLinkRows[middle].key);
        if (order == 0) return &ck2net::kScopeLinkRows[middle];
        if (order < 0) {
            high = middle - 1;
        } else {
            low = middle + 1;
        }
    }
    return nullptr;
}

void* ScopeLinkContext() {
#if defined(CK2NET_TEST_SEAMS)
    if (g_scopeLinkContextOverride != nullptr) return g_scopeLinkContextOverride;
#endif
    const Ck2NetClauseAttribution* attribution = Ck2NetClause_Current();
    return attribution != nullptr ? attribution->context : nullptr;
}

// MSVC refuses __try in a function that needs unwinding: each helper holds no destructor.
bool ScopeLinkReadVtable(const void* context, void** vtable) {
    *vtable = nullptr;
    __try {
        *vtable = *static_cast<void* const*>(context);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ScopeLinkCloneInto(void* destination, const void* source) {
    __try {
        g_scopeLink.cloneContext(destination, source, 1);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// Shallow: the clone drops the target table (0x1406D5510#L111-L112), so a caller that only
// needs the scope fields pays no copy of it and the destructor frees nothing it did not own.
bool ScopeLinkCloneShallow(void* destination, const void* source) {
    __try {
        g_scopeLink.cloneContext(destination, source, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ScopeLinkSetScopeCharacter(void* context, void* character) {
    __try {
        g_scopeLink.setCharacter(context, character);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ScopeLinkChainCopy(void* destination, const void* source, int depth) {
    if (g_scopeLink.chainCopy == nullptr) return false;
    __try {
        g_scopeLink.chainCopy(destination, source, depth);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ScopeLinkResolveValue(std::int32_t* value, const void* in, void* out) {
    __try {
        g_scopeLink.resolve(value, in, out, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The class's own slot 7 clear: the reader calls it before materializing a non-character kind
// (0x1406DB670#L2044, the clear at 0x1406D5400#L16).
bool ScopeLinkClearContext(void* context) {
    __try {
        auto vtable = *reinterpret_cast<void** const*>(context);
        reinterpret_cast<void (*)(void*)>(vtable[7])(context);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void ScopeLinkDestroyContext(void* context) {
    __try {
        g_scopeLink.destroyContext(context);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// A character is alive when the engine's own validity bit is set - the test IsValid makes
// and the test the event-target read arm makes before it hands the entry's character back
// (0x1406DB670#L2050). The empty singletons fail it, so a dead or empty slot answers 0.
bool ScopeLinkCharacterAlive(void* character) {
    if (character == nullptr) return false;
    __try {
        return (*(static_cast<unsigned char*>(character) + 0x1e9) & 2) != 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The save arm stores a scope object, not a character: it walks its first
// argument to the chain root whose +0xe8 holds the table (0x1406D58B0#L41-L60), then picks the
// kind from the scratch scope's payload slots - a nonzero +0x14 a province id (#L68-L73), a
// live +0x48 a character (#L75-L87), a +0x60 whose vtable +0x40 answers a title (#L88-L103) -
// and clears every slot before writing the one it picked (0x1406D7DF0#L11-L33). The subject
// therefore rides a shallow clone of the call's context; the table write still lands in the
// live context's root, which is passed first.
bool ScopeLinkCallSaveArm(void* context, void* scope, int nameIndex) {
    __try {
        g_eventTargetSave(context, nameIndex, scope, 0);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

// The temporary reference the scratch scope holds, so the context destructor's release is
// balanced (0x1406D3BC0#L41-L47). The arm makes the same one for the entry's copy (#L98-L101).
bool ScopeLinkAddTitleRef(void* title) {
    __try {
        InterlockedIncrement(reinterpret_cast<volatile LONG*>(
            static_cast<unsigned char*>(title) + kScopeTitleRefOffset));
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void ScopeLinkReleaseTitleRef(void* title) {
    __try {
        InterlockedDecrement(reinterpret_cast<volatile LONG*>(
            static_cast<unsigned char*>(title) + kScopeTitleRefOffset));
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
}

// One clone path for a save and a fire: a shallow clone of the calling context
// with the payload slot the kind names set, so the engine reads the subject from the context.
// The clone drops its own target table and shares the caller's root, so the names saved before
// the call are the ones the later body reads. The caller's storage keeps the lifetime; false
// leaves nothing to destroy.
bool ScopeLinkCarryScopeKind(unsigned char* storage, void* context, int kind, void* object) {
    if (!g_scopeLinkWired) return false;
    *reinterpret_cast<void**>(storage) = g_scopeLink.contextVtable;
    if (!ScopeLinkCloneShallow(storage, context)) return false;
    bool applied = false;
    switch (kind) {
        case ck2net::kKindCharacter:
            applied = ScopeLinkSetScopeCharacter(storage, object);
            break;
        case ck2net::kKindTitle:
            // The class's clear zeroes +0x10/+0x14 and makes +0x48 the empty character
            // (0x1406D5400#L11-L28), so the arm reaches +0x60.
            if (!ScopeLinkAddTitleRef(object)) break;
            if (!ScopeLinkClearContext(storage)) {
                ScopeLinkReleaseTitleRef(object);
                break;
            }
            *reinterpret_cast<void**>(storage + kScopeObjectOffset) = object;
            applied = true;
            break;
        case ck2net::kKindProvince:
            if (!ScopeLinkClearContext(storage)) break;
            *reinterpret_cast<std::uint32_t*>(storage + kScopeProvinceMarkerOffset) = 1;
            *reinterpret_cast<std::uint32_t*>(storage + kScopeProvinceIdOffset) =
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(object));
            applied = true;
            break;
        default:
            break;
    }
    if (!applied) {
        ScopeLinkDestroyContext(storage);
        return false;
    }
    return true;
}

bool ScopeLinkCallSave(void* context, void* object, int kind, int nameIndex) {
    if (!g_scopeLinkWired || g_eventTargetSave == nullptr) return false;
    alignas(16) unsigned char scratch[kScopeContextSize] = {};
    if (!ScopeLinkCarryScopeKind(scratch, context, kind, object)) return false;
    const bool answered = ScopeLinkCallSaveArm(context, scratch, nameIndex);
    ScopeLinkDestroyContext(scratch);
    return answered;
}

bool ScopeLinkCarryScope(unsigned char* storage, void* context, void* character) {
    return ScopeLinkCarryScopeKind(storage, context, ck2net::kKindCharacter, character);
}

// A script fire's pre-arm context (0x1405A0970#L132-L151): the fired event starts a fresh chain
// (ROOT and PREV point at the context itself) and its FROM is a chain copy of the firing body's
// base scope, *context+0xb0 - not the body's own FROM. The node is stored at +0xf8 the way
// FUN_1406D3E60 stores it, so the carry's own destructor frees it and its chain children.
bool ScopeLinkBuildEventChain(unsigned char* carry, void* context, void* from) {
    if (!g_scopeLinkWired || g_scopeLink.chainCopy == nullptr || g_scopeLink.allocate == nullptr ||
        g_scopeLink.deallocate == nullptr) {
        return false;
    }
    void* base = *reinterpret_cast<void**>(static_cast<unsigned char*>(context) + kScopeRootOffset);
    if (base == nullptr) base = context;

    auto* node = static_cast<unsigned char*>(g_scopeLink.allocate(kScopeContextSize));
    if (node == nullptr) return false;
    std::memset(node, 0, kScopeContextSize);
    *reinterpret_cast<void**>(node) = g_scopeLink.contextVtable;
    if (!ScopeLinkCloneInto(node, base)) {
        g_scopeLink.deallocate(node);  // half-built: an engine destructor could free a stale slot
        return false;
    }
    if (from != nullptr && !ScopeLinkSetScopeCharacter(node, from)) {
        ScopeLinkDestroyContext(node);
        g_scopeLink.deallocate(node);
        return false;
    }
    if (!ScopeLinkChainCopy(node, base, 1)) {
        ScopeLinkDestroyContext(node);
        g_scopeLink.deallocate(node);
        return false;
    }
    // Every node of the new FROM chain roots at the fired context, as 0x1405A0970#L143-L150 does:
    // that walk runs until a node's FROM is itself, with no count of its own. What bounds it is the
    // chain copy: 0x1406D3F90 stops rebuilding at depth 6, so a copied chain is at most five nodes.
    void* cursor = node;
    while (cursor != nullptr) {
        *reinterpret_cast<void**>(static_cast<unsigned char*>(cursor) + kScopeRootOffset) = carry;
        void* next = *reinterpret_cast<void**>(static_cast<unsigned char*>(cursor) + kScopeFromOffset);
        if (next == nullptr || next == cursor) break;
        cursor = next;
    }
    *reinterpret_cast<void**>(carry + kScopeRootOffset) = carry;
    *reinterpret_cast<void**>(carry + kScopePrevOffset) = carry;
    *reinterpret_cast<void**>(carry + kScopeFromOffset) = node;
    *reinterpret_cast<void**>(carry + kScopeOwnedFromOffset) = node;
    return true;
}

void ScopeLinkDropScopeCarry(void* storage) { ScopeLinkDestroyContext(storage); }

bool BuildScopeLinkEngine() {
    g_scopeLinkWired = false;
    g_eventTargetSave = nullptr;
    std::uintptr_t resolve = 0;
    std::uintptr_t cloneContext = 0;
    std::uintptr_t destroyContext = 0;
    std::uintptr_t setCharacter = 0;
    std::uintptr_t contextVtable = 0;
    std::uintptr_t eventTargetSave = 0;
    std::uintptr_t chainCopy = 0;
    std::uintptr_t allocate = 0;
    std::uintptr_t deallocate = 0;
    std::uintptr_t contextField58Cell = 0;
    std::uintptr_t contextField20Cell = 0;
    std::uintptr_t contextFieldA0Cell = 0;
    std::uintptr_t nullCharacterCell = 0;
    std::uintptr_t contextField28Cell = 0;

    const bool haveResolve = ResolveId(kIdScopeResolver, "the scope resolver", resolve);
    const bool haveClone = ResolveId(kIdScopeCloneContext, "the context clone", cloneContext);
    const bool haveDestroy = ResolveId(kIdScopeDestroyContext, "the context destructor",
                                       destroyContext);
    const bool haveCharacter = ResolveId(kIdScopeSetCharacter, "the context character setter",
                                         setCharacter);
    const bool haveVtable = ResolveId(kIdScopeContextVtable, "the context vtable", contextVtable);
    const bool haveEventTargetSave =
        ResolveId(kIdEventTargetSave, "the event target save arm (SaveAsTarget)", eventTargetSave);
    const bool haveChainCopy = ResolveId(kIdScopeChainCopy, "the scope chain copy", chainCopy);
    const bool haveAllocate = ResolveId(kIdDecisionAlloc, "the engine allocator", allocate);
    const bool haveDeallocate = ResolveId(kIdDecisionFree, "the engine free", deallocate);
    if (haveEventTargetSave)
        g_eventTargetSave = reinterpret_cast<decltype(g_eventTargetSave)>(eventTargetSave);
    const bool haveContextFields =
        ResolveId(kIdContextField58Cell, "the context +0x58 cell", contextField58Cell) &&
        ResolveId(kIdContextField20Cell, "the context +0x20 cell", contextField20Cell) &&
        ResolveId(kIdContextFieldA0Cell, "the context +0xa0 cell", contextFieldA0Cell) &&
        ResolveId(kIdNullCharacterCell, "the context +0x48 cell", nullCharacterCell) &&
        ResolveId(kIdContextField28Cell, "the context +0x28 cell", contextField28Cell);
    if (!haveContextFields) {
        Log(1, "scope link: an evaluation-context default cell did not resolve - the on-demand "
               "event route is refused in this load");
    }

    if (!haveResolve || !haveClone || !haveDestroy || !haveCharacter || !haveVtable ||
        !haveChainCopy || !haveAllocate || !haveDeallocate) {
        Log(2, "ScopeLink is disabled in this load: an address it rests on did not resolve "
               "above, so every navigation key answers 0 and every fire is refused");
        return false;
    }

    g_scopeLink = ScopeLinkEngine{};
    g_scopeLink.version = kScopeLinkEngineVersion;
    g_scopeLink.contextVtable = reinterpret_cast<void**>(contextVtable);
    g_scopeLink.resolve = reinterpret_cast<decltype(g_scopeLink.resolve)>(resolve);
    g_scopeLink.cloneContext = reinterpret_cast<decltype(g_scopeLink.cloneContext)>(cloneContext);
    g_scopeLink.destroyContext = reinterpret_cast<decltype(g_scopeLink.destroyContext)>(destroyContext);
    g_scopeLink.setCharacter = reinterpret_cast<decltype(g_scopeLink.setCharacter)>(setCharacter);
    g_scopeLink.chainCopy = reinterpret_cast<decltype(g_scopeLink.chainCopy)>(chainCopy);
    g_scopeLink.allocate = reinterpret_cast<decltype(g_scopeLink.allocate)>(allocate);
    g_scopeLink.deallocate = reinterpret_cast<decltype(g_scopeLink.deallocate)>(deallocate);
    g_scopeLink.contextField58Cell = reinterpret_cast<void*>(contextField58Cell);
    g_scopeLink.contextField20Cell = reinterpret_cast<void*>(contextField20Cell);
    g_scopeLink.contextFieldA0Cell = reinterpret_cast<void*>(contextFieldA0Cell);
    g_scopeLink.nullCharacterCell = reinterpret_cast<void*>(nullCharacterCell);
    g_scopeLink.contextField28Cell = reinterpret_cast<void*>(contextField28Cell);
    g_scopeLinkWired = true;
    Log(0, "scope link ready: resolver 0x%llx, context vtable 0x%llx, %d named keys "
           "(%d settled, %d inferred), event target save %s",
        static_cast<unsigned long long>(resolve),
        static_cast<unsigned long long>(contextVtable), ck2net::kScopeLinkRowCount,
        ck2net::kScopeLinkSettledCount, ck2net::kScopeLinkInferredCount,
        g_eventTargetSave != nullptr ? "ready" : "not resolved");
    return true;
}


int ScopeLinkCallTargetOnContext(const ScopeLinkTarget& target, void* live, void* scope,
                                 void** outObject, int* outKind, unsigned* reason) {
    *reason = 0;
    if (!g_scopeLinkWired) {
        *reason = kScopeLinkReasonNoEngine;
        return 0;
    }
    if (live == nullptr) {
        *reason = kScopeLinkReasonNoContext;
        return 0;
    }
    void* liveVtable = nullptr;
    if (!ScopeLinkReadVtable(live, &liveVtable)) {
        *reason = kScopeLinkReasonFault;
        return 0;
    }
    if (liveVtable != g_scopeLink.contextVtable) {
        *reason = kScopeLinkReasonForeignContext;
        return 0;
    }

    alignas(16) unsigned char in[kScopeContextSize] = {};
    alignas(16) unsigned char out[kScopeContextSize] = {};
    bool inLive = false;
    bool outLive = false;
    int answer = 0;
    void* resultObject = nullptr;
    int resultKind = 0;
    unsigned failure = 0;

    *reinterpret_cast<void**>(in) = g_scopeLink.contextVtable;
    if (!ScopeLinkCloneInto(in, live)) {
        failure = kScopeLinkReasonFault;
    } else {
        inLive = true;
// 1 means not attempted or succeeded: the nav switch only ever writes 0 (section 4).
        in[kScopeLinkResultOffset] = 1;
        if (!ScopeLinkSetScopeCharacter(in, scope)) {
            failure = kScopeLinkReasonFault;
        } else {
            *reinterpret_cast<void**>(out) = g_scopeLink.contextVtable;
            if (!ScopeLinkCloneInto(out, in)) {
                failure = kScopeLinkReasonFault;
            } else {
                outLive = true;
                auto* result = static_cast<unsigned char*>(out);
                *reinterpret_cast<std::int32_t*>(result + kScopeKindTokenOffset) =
                    kScopeKindTokenNone;

                std::int32_t value[kScopeValueSize / sizeof(std::int32_t)] = {};
                value[kScopeValueIdIndex] = target.tokenId;
                if (!ScopeLinkResolveValue(value, in, out)) {
                    failure = kScopeLinkReasonFault;
                } else if (result[kScopeLinkResultOffset] == 0) {
                    answer = 0;
                } else {
                    const std::int32_t kindToken =
                        *reinterpret_cast<const std::int32_t*>(result + kScopeKindTokenOffset);
                    const std::uint32_t marker =
                        *reinterpret_cast<const std::uint32_t*>(result + kScopeProvinceMarkerOffset);
                    if (kindToken != kScopeKindTokenNone) {
                        answer = -1;
                        failure = kScopeLinkReasonKindToken;
                    } else if (marker == 1) {
                        if (target.strictKind && target.kind != ck2net::kKindProvince) {
                            answer = -1;
                            failure = kScopeLinkReasonDeclaredKind;
                        } else {
                            answer = 1;
                            resultKind = ck2net::kKindProvince;
                            resultObject = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                                *reinterpret_cast<const std::uint32_t*>(
                                    result + kScopeProvinceIdOffset)));
                        }
                    } else if (target.slot == ck2net::kSlotProvince) {
                        answer = -1;
                        failure = kScopeLinkReasonProvinceMarker;
                    } else if (target.slot == ck2net::kSlotCharacter) {
                        answer = 1;
                        resultKind = target.kind;
                        resultObject = *reinterpret_cast<void**>(result + kScopeCharacterOffset);
                    } else if (target.slot == ck2net::kSlotObject) {
                        answer = 1;
                        resultKind = target.kind;
                        resultObject = *reinterpret_cast<void**>(result + kScopeObjectOffset);
                    } else if (target.slot == ck2net::kSlotBloodline) {
                        answer = 1;
                        resultKind = target.kind;
                        resultObject = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                            *reinterpret_cast<const std::uint32_t*>(
                                result + kScopeBloodlineIdOffset)));
                    } else {
                        answer = -1;
                        failure = kScopeLinkReasonUnsettled;
                    }
                }
            }
        }
    }

// out first: the wrapper leaves out+0xc0 pointing at in.
    if (outLive) ScopeLinkDestroyContext(out);
    if (inLive) ScopeLinkDestroyContext(in);

    if (failure != 0) {
        *reason = failure;
        if (failure == kScopeLinkReasonFault) answer = 0;
    }
    if (answer == 1) {
        if (outObject != nullptr) *outObject = resultObject;
        if (outKind != nullptr) *outKind = resultKind;
    }
    return answer;
}

// One event-target read answering the kind the reader filled. The reader has no kind
// field: it materializes the first populated payload slot of the entry (0x1406DB670#L2042-L2124),
// and the save arm resets every slot before writing one (0x1406D7DF0#L11-L33), so the slot that
// fills the out context is the saved kind. The receiver plays no part: the engine hands its resolver
// the context and the name (0x1406DB670#L2039), so only the call's own context is cloned. The out
// context is cleared first because the character branch skips its own clear when the target already
// equals out+0x48 and is alive (0x1400EBA10#L8) while out+0x10/+0x14 arrive from the live body
// (0x1406D5510#L16): a character read from a province-scoped body would otherwise answer that
// body's province id. A slot this entry cannot name answers kKindObject, nothing answers 0 with no
// line.
int ScopeLinkCallEventTarget(int nameIndex, void** outObject, int* outKind, bool* outFaulted) {
    if (outObject != nullptr) *outObject = nullptr;
    if (outKind != nullptr) *outKind = 0;
    if (outFaulted != nullptr) *outFaulted = false;
    if (!g_scopeLinkWired) return 0;
    void* live = ScopeLinkContext();
    if (live == nullptr) return 0;
    void* liveVtable = nullptr;
    if (!ScopeLinkReadVtable(live, &liveVtable) || liveVtable != g_scopeLink.contextVtable) return 0;

    alignas(16) unsigned char in[kScopeContextSize] = {};
    alignas(16) unsigned char out[kScopeContextSize] = {};
    alignas(16) unsigned char cleared[kScopeContextSize] = {};
    *reinterpret_cast<void**>(in) = g_scopeLink.contextVtable;
    bool inLive = false;
    bool outLive = false;
    bool faulted = false;
    int answer = 0;
    void* resultObject = nullptr;
    int resultKind = ck2net::kKindNone;

    if (!ScopeLinkCloneInto(in, live)) {
        answer = 0;
        faulted = true;
    } else {
        inLive = true;
        in[kScopeLinkResultOffset] = 1;
        *reinterpret_cast<void**>(out) = g_scopeLink.contextVtable;
        if (!ScopeLinkCloneInto(out, in)) {
            answer = 0;
            faulted = true;
        } else {
            outLive = true;
            auto* result = static_cast<unsigned char*>(out);
            *reinterpret_cast<std::int32_t*>(result + kScopeKindTokenOffset) =
                kScopeKindTokenNone;
            std::int32_t value[kScopeValueSize / sizeof(std::int32_t)] = {};
            value[kScopeValueTargetIndex] = nameIndex;
            reinterpret_cast<unsigned char*>(value)[kScopeValueEventTargetFlag] =
                kScopeValueEventTarget;
            if (!ScopeLinkClearContext(out)) {
                answer = 0;
                faulted = true;
            } else {
                std::memcpy(cleared, out, kScopeContextSize);
                if (!ScopeLinkResolveValue(value, in, out)) {
                    answer = 0;
                    faulted = true;
                } else if (result[kScopeLinkResultOffset] == 0) {
                    answer = 0;
                } else if (*reinterpret_cast<const std::uint32_t*>(
                               result + kScopeProvinceMarkerOffset) == 1) {
                    answer = 1;
                    resultKind = ck2net::kKindProvince;
                    resultObject = reinterpret_cast<void*>(static_cast<std::uintptr_t>(
                        *reinterpret_cast<const std::uint32_t*>(result + kScopeProvinceIdOffset)));
                } else if (*reinterpret_cast<void**>(result + kScopeCharacterOffset) !=
                           *reinterpret_cast<void**>(cleared + kScopeCharacterOffset)) {
                    answer = 1;
                    resultKind = ck2net::kKindCharacter;
                    resultObject = *reinterpret_cast<void**>(result + kScopeCharacterOffset);
                } else if (*reinterpret_cast<void**>(result + kScopeObjectOffset) !=
                           *reinterpret_cast<void**>(cleared + kScopeObjectOffset)) {
                    answer = 1;
                    resultKind = ck2net::kKindTitle;
                    resultObject = *reinterpret_cast<void**>(result + kScopeObjectOffset);
                } else if (std::memcmp(result, cleared, kScopeContextSize) != 0) {
                    answer = 1;
                    resultKind = ck2net::kKindObject;
                }
            }
        }
    }

    if (outLive) ScopeLinkDestroyContext(out);
    if (inLive) ScopeLinkDestroyContext(in);

    if (answer == 1) {
        if (outObject != nullptr) *outObject = resultObject;
        if (outKind != nullptr) *outKind = resultKind;
    } else if (outFaulted != nullptr) {
        *outFaulted = faulted;
    }
    return answer;
}

int ScopeLinkCallTarget(const ScopeLinkTarget& target, void* scope, void** outObject,
                        int* outKind, unsigned* reason) {
    return ScopeLinkCallTargetOnContext(target, ScopeLinkContext(), scope, outObject, outKind,
                                        reason);
}

int ScopeLinkCall(const ck2net::ScopeLinkRow* row, void* scope, void** outObject,
                  int* outKind, unsigned* reason) {
    const ScopeLinkTarget target{row->id, row->slot, row->kind, false};
    return ScopeLinkCallTarget(target, scope, outObject, outKind, reason);
}

void LogScopeLinkReason(const ck2net::ScopeLinkRow* row, unsigned reason) {
    switch (reason) {
        case kScopeLinkReasonUnsettled:
            Log(2, "ScopeLink '%s' (id %d): its arm was read and writes no ABI slot this entry can "
                   "hand back (+0x18/+0x20/+0x28/+0x30/+0x3c/+0x90/+0xa0, or a slot that varies) - "
                   "refused rather than guessed",
                row->key, row->id);
            break;
        case kScopeLinkReasonInferred:
            Log(2, "ScopeLink '%s' (id %d): its kind is inferred from the census slot, not read "
                   "from the arm - refused",
                row->key, row->id);
            break;
        case kScopeLinkReasonNoEngine:
            Log(2, "ScopeLink '%s': the scope engine did not resolve in this load - answering 0",
                row->key);
            break;
        case kScopeLinkReasonNoContext:
            Log(2, "ScopeLink '%s': no evaluation context to navigate from - call it inside a "
                   "body - answering 0",
                row->key);
            break;
        case kScopeLinkReasonForeignContext:
            Log(2, "ScopeLink '%s': the current context is not the class this entry was built "
                   "for - answering 0",
                row->key);
            break;
        case kScopeLinkReasonFault:
            Log(2, "ScopeLink '%s': an engine call faulted - answered like a link that did not "
                   "resolve",
                row->key);
            break;
        case kScopeLinkReasonKindToken:
            Log(2, "ScopeLink '%s': the arm wrote a kind token no navigation arm in this build is "
                   "known to write - refused",
                row->key);
            break;
        case kScopeLinkReasonProvinceMarker:
            Log(2, "ScopeLink '%s': a province row's arm did not set the +0x10 marker - refused "
                   "rather than read +0x14",
                row->key);
            break;
        case kScopeLinkReasonDeclaredKind:
            Log(2, "ScopeLink value '%s' (id %d): this key's arm produces a kind that is "
                   "not the character the value parameter declares - refused",
                row->key, row->id);
            break;
        case kScopeLinkReasonValueEmpty:
            Log(2, "ScopeLink value '%s' (id %d): the link did not resolve (empty target) - "
                   "answering false",
                row->key, row->id);
            break;
        default:
            break;
    }
}

// The HTTP route's navigation read: resolves one named key against a caller-built evaluation
// context (the pump tick has no body attribution, so the route builds its own route context).
int ResolveScopeLinkInContext(void* live, void* scope, const char* key, void** outObject,
                              int* outKind) noexcept {
    if (outObject != nullptr) *outObject = nullptr;
    if (outKind != nullptr) *outKind = 0;
    if (!g_scopeLinkWired || live == nullptr || scope == nullptr || key == nullptr ||
        key[0] == '\0')
        return 0;
    const ck2net::ScopeLinkRow* row = FindScopeLinkRow(key);
    if (row == nullptr || row->basis != ck2net::kRowBasisBody) return 0;
    const int rowIndex = static_cast<int>(row - ck2net::kScopeLinkRows);
    const ScopeLinkTarget target{row->id, row->slot, row->kind, false};
    unsigned reason = 0;
    const int answer =
        ScopeLinkCallTargetOnContext(target, live, scope, outObject, outKind, &reason);
    if (reason != 0 && ReportScopeLinkRow(rowIndex, reason)) LogScopeLinkReason(row, reason);
    return answer;
}

int __cdecl TableScopeLink(void* scope, const char* key, void** outObject, int* outKind) {
    if (outObject != nullptr) *outObject = nullptr;
    if (outKind != nullptr) *outKind = 0;

    if (key == nullptr || key[0] == '\0') {
        Log(2, "ScopeLink: an empty key is not a navigation key");
        return -1;
    }

    const ck2net::ScopeLinkRow* row = FindScopeLinkRow(key);
    if (row == nullptr) {
        if (ReportScopeLinkKey(key)) {
            Log(2, "ScopeLink: '%s' is not a navigation key (no arm in FUN_1406db670) - refused",
                key);
        }
        return -1;
    }
    const int rowIndex = static_cast<int>(row - ck2net::kScopeLinkRows);

    if (row->basis != ck2net::kRowBasisBody) {
        const unsigned reason = row->basis == ck2net::kRowBasisInferred
                                    ? kScopeLinkReasonInferred
                                    : kScopeLinkReasonUnsettled;
        if (ReportScopeLinkRow(rowIndex, reason)) LogScopeLinkReason(row, reason);
        return -1;
    }

    unsigned reason = 0;
    const int answer = ScopeLinkCall(row, scope, outObject, outKind, &reason);
    if (reason != 0 && ReportScopeLinkRow(rowIndex, reason)) LogScopeLinkReason(row, reason);
    return answer;
}

const ck2net::ScopeLinkRow* FindScopeLinkRowById(int id) {
    for (int index = 0; index < ck2net::kScopeLinkRowCount; ++index) {
        if (ck2net::kScopeLinkRows[index].id == id) return &ck2net::kScopeLinkRows[index];
    }
    return nullptr;
}

bool ClaimScopeValueReport(unsigned* reportedFlags, unsigned bit) {
    if (reportedFlags == nullptr) return true;
    if ((*reportedFlags & bit) != 0) return false;
    *reportedFlags |= bit;
    return true;
}

const char* ScopeValueFamily(int tokenId, const char* text) {
    switch (tokenId) {
        case 10425: return "this (a context token)";
        case 10731: return "prevprevprev (a context token)";
        case 10732: return "prevprevprevprev (a context token)";
        default: break;
    }
    if (text == nullptr || text[0] == '\0') return nullptr;
    if (text[0] == 'c' && text[1] == '_') return "c_<id> (a county title)";
    if ((text[0] == 'k' || text[0] == 'e' || text[0] == 'd' || text[0] == 'b') &&
        text[1] == '_')
        return "a title literal";
    if (std::strncmp(text, "event_target:", 13) == 0) return "event_target:name";
    if (std::strncmp(text, "persistent_event_target:", 24) == 0)
        return "persistent_event_target:name";
    return nullptr;
}

int ResolveScopeValue(void* scope, int tokenId, const char* text, int declaredKind,
                      void** outObject, int* outKind, unsigned* reportedFlags) {
    if (outObject != nullptr) *outObject = nullptr;
    if (outKind != nullptr) *outKind = 0;

    const ck2net::ScopeLinkRow* row = FindScopeLinkRowById(tokenId);
    if (row == nullptr) {
        const char* name = text != nullptr && text[0] != '\0' ? text : "?";
        if (ClaimScopeValueReport(reportedFlags, CK2NET_SCOPE_REPORTED_NOT_KEY)) {
            const char* family = ScopeValueFamily(tokenId, text);
            if (family != nullptr) {
                Log(2, "ScopeLink value '%s' (id %d): %s needs the value record's flag or "
                       "name, and this record is rebuilt from the id alone - refused, the "
                       "trigger answers false or the effect is skipped",
                    name, tokenId, family);
            } else {
                Log(2, "ScopeLink value '%s' (id %d): not a navigation key (no arm in "
                       "FUN_1406db670) - refused, the trigger answers false or the effect is "
                       "skipped",
                    name, tokenId);
            }
        }
        return -1;
    }
    const int rowIndex = static_cast<int>(row - ck2net::kScopeLinkRows);

    if (row->basis != ck2net::kRowBasisBody) {
        const unsigned reason = row->basis == ck2net::kRowBasisInferred
                                    ? kScopeLinkReasonInferred
                                    : kScopeLinkReasonUnsettled;
        if (ReportScopeLinkRow(rowIndex, reason)) LogScopeLinkReason(row, reason);
        return -1;
    }

    if (row->kind != declaredKind) {
        if (ClaimScopeValueReport(reportedFlags, CK2NET_SCOPE_REPORTED_KIND)) {
            LogScopeLinkReason(row, kScopeLinkReasonDeclaredKind);
        }
        return -1;
    }

    const ScopeLinkTarget target{tokenId, row->slot, declaredKind, true};
    unsigned reason = 0;
    const int answer = ScopeLinkCallTarget(target, scope, outObject, outKind, &reason);
    if (reason == kScopeLinkReasonDeclaredKind) {
        if (ClaimScopeValueReport(reportedFlags, CK2NET_SCOPE_REPORTED_KIND)) {
            LogScopeLinkReason(row, kScopeLinkReasonDeclaredKind);
        }
    } else if (reason != 0 && ReportScopeLinkRow(rowIndex, reason)) {
        LogScopeLinkReason(row, reason);
    }
    if (answer == 0 && reason == 0) {
        if (ClaimScopeValueReport(reportedFlags, CK2NET_SCOPE_REPORTED_EMPTY)) {
            LogScopeLinkReason(row, kScopeLinkReasonValueEmpty);
        }
    }
    return answer;
}

int ResolveScopeValueByName(void* scope, const char* word, int declaredKind,
                            void** outObject, int* outKind, unsigned* reportedFlags) {
    if (word == nullptr || word[0] == '\0') return -1;
    const ck2net::ScopeLinkRow* row = FindScopeLinkRow(word);
    const int tokenId = row != nullptr ? row->id : ck2net::kUnknownWordKind;
    return ResolveScopeValue(scope, tokenId, word, declaredKind, outObject, outKind,
                             reportedFlags);
}

// Root/From/Prev read the call's own context (+0xb0/+0xb8/+0xc0), not the argument.
void* __cdecl TableRoot(void*) {
    return Ck2NetClause_ContextCharacter(ScopeLinkContext(), CK2NET_CONTEXT_ROOT);
}

void* __cdecl TableFrom(void*) {
    return Ck2NetClause_ContextCharacter(ScopeLinkContext(), CK2NET_CONTEXT_FROM);
}

void* __cdecl TablePrev(void*) {
    return Ck2NetClause_ContextCharacter(ScopeLinkContext(), CK2NET_CONTEXT_PREV);
}

// The province the call's evaluation context is scoped to. The entry reads the +0x14 dword alone,
// as the engine's own province readers gate on that dword only: 0x140188EA0#L14 reads it as a
// ushort, 0x140B06930#L30 tests the dword for zero, #L34 loads the dword and #L57 indexes the
// world's province table with its low 16 bits. The building arm clears the context and writes the
// holding province object's +0xe8 u16 id into +0x14 (it also sets +0x10 = 1) at 0x1409FC8B0#L67-L71,
// then gates the building clauses on that id being nonzero (#L71). This entry does not check +0x10:
// no engine reader does, and a non-province context carries +0x14 = 0 - the class clear zeroes the
// +0x10/+0x14 qword (0x1406D5400#L16) and the non-province arms clear before setting a subject.
// +0x14 = 0 answers 0; CTechLevelTrigger's zero branch (0x140B06930#L30, #L35) jumps past the /1000
// at #L77 to the comparison at #L78 with the level initialized 0 at #L29.
int __cdecl TableScopeProvince(void*) {
    void* context = ScopeLinkContext();
    if (context == nullptr) return 0;
    std::uint32_t value = 0;
    __try {
        value = *reinterpret_cast<std::uint32_t*>(static_cast<unsigned char*>(context) +
                                                   kScopeProvinceIdOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
    if (value == 0) return 0;
    return static_cast<int>(value & 0xffffu);
}

// The title the call's FROMFROM scope carries. The FROMFROM arm reads the FROM pointer at the
// context's +0xB8 and the FROMFROM pointer at that FROM context's +0xB8 (0x1406E30C0#L15-L16)
// and fails a self hop (0x1406E30C0#L17-L19); on the building browser the second hop is the
// holding title scope whose +0x60 is the title (0x1401A0180#L632-L634, #L696, #L730). The value
// side `title = FROMFROM` resolves the same from->from context (0x1406EA880#L68) and
// 0x1406E7BA0#L37 returns its +0x60. A null body context, null hop, self hop or null slot
// answers null; a fault answers null.
void* __cdecl TableScopeFromfromTitle(void*) {
    void* context = ScopeLinkContext();
    if (context == nullptr) return nullptr;
    void* title = nullptr;
    __try {
        void* from = *reinterpret_cast<void**>(static_cast<unsigned char*>(context) +
                                               kScopeFromOffset);
        if (from == nullptr) return nullptr;
        void* fromfrom = *reinterpret_cast<void**>(static_cast<unsigned char*>(from) +
                                                   kScopeFromOffset);
        if (fromfrom == nullptr || fromfrom == from) return nullptr;
        title = *reinterpret_cast<void**>(static_cast<unsigned char*>(fromfrom) +
                                          kScopeObjectOffset);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    return title;
}

unsigned char __cdecl TableCheck(void* character, const char* text) {
    if (!g_tier2Wired) {
        NotWired(kSlotCheck, "false");
        return 0;
    }
    const Ck2NetClauseAttribution* attribution = Ck2NetClause_Current();
    const char* modId = attribution != nullptr ? attribution->modId : nullptr;
    unsigned char result = 0;
    __try {
        result = Ck2NetTier2_Check(ScopeLinkContext(), character, text, modId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "Tier 2 Check faulted (exception 0x%08lx) - answering false",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

void __cdecl TableDo(void* character, const char* text) {
    if (!g_tier2Wired) {
        NotWired(kSlotDo, "a no-op");
        return;
    }
    const Ck2NetClauseAttribution* attribution = Ck2NetClause_Current();
    const char* modId = attribution != nullptr ? attribution->modId : nullptr;
    __try {
        Ck2NetTier2_Do(ScopeLinkContext(), character, text, modId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "Tier 2 Do faulted (exception 0x%08lx) - nothing ran", GetExceptionCode());
    }
}

unsigned char __cdecl TableHasModifier(void* character, const char* name) {
    unsigned char result = 0;
    __try {
        result = Ck2NetModifier_Has(character, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "HasModifier faulted (exception 0x%08lx) - answering false", GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableAddModifier(void* character, const char* name, int days,
                                       unsigned char hidden) {
    unsigned char result = 0;
    __try {
        result = Ck2NetModifier_Add(character, name, days, hidden);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "AddModifier faulted (exception 0x%08lx) - nothing was added", GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableAddModifierInherit(void* character, const char* name, int days,
                                              unsigned char hidden, unsigned char inherit) {
    unsigned char result = 0;
    __try {
        result = Ck2NetModifier_AddWith(character, name, days, hidden, inherit);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "AddModifierInherit faulted (exception 0x%08lx) - nothing was added",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableRemoveModifier(void* character, const char* name) {
    unsigned char result = 0;
    __try {
        result = Ck2NetModifier_Remove(character, name);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "RemoveModifier faulted (exception 0x%08lx) - nothing was removed",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableRemoveModifiers(void* character) {
    unsigned char result = 0;
    __try {
        result = Ck2NetModifier_RemoveAll(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "RemoveModifiers faulted (exception 0x%08lx) - nothing was removed",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableModifierDaysLeft(void* character, const char* name, int* outDays) {
    unsigned char result = 0;
    __try {
        result = Ck2NetModifier_DaysLeft(character, name, outDays);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "ModifierDaysLeft faulted (exception 0x%08lx) - answering no days",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

int __cdecl TableModifierReduceDays(void* character, const char* name, int days, int* outDays) {
    int result = 0;
    __try {
        result = Ck2NetModifier_ReduceDays(character, name, days, outDays);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "ModifierReduceDays faulted (exception 0x%08lx) - nothing was changed",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

int __cdecl TableModifierExtendDays(void* character, const char* name, int days, int* outDays) {
    int result = 0;
    __try {
        result = Ck2NetModifier_ExtendDays(character, name, days, outDays);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "ModifierExtendDays faulted (exception 0x%08lx) - nothing was changed",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

unsigned char __cdecl TableFlagDaysLeft(void* character, const char* name, int* outDays) {
    unsigned char result = 0;
    __try {
        result = ck2net::CharacterFlagDaysLeft(character, name, outDays);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "FlagDaysLeft faulted (exception 0x%08lx) - answering no days", GetExceptionCode());
        result = 0;
    }
    return result;
}

void __cdecl TableSetTimedFlag(void* character, const char* name, int days) {
    __try {
        ck2net::CharacterSetTimedFlag(character, name, days);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "SetTimedFlag faulted (exception 0x%08lx) - nothing was written", GetExceptionCode());
    }
}

int __cdecl TableReduceFlagDays(void* character, const char* name, int days, int* outDays) {
    int result = 0;
    __try {
        result = ck2net::CharacterReduceFlagDays(character, name, days, outDays);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "ReduceFlagDays faulted (exception 0x%08lx) - nothing was changed",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

int __cdecl TableExtendFlagDays(void* character, const char* name, int days, int* outDays) {
    int result = 0;
    __try {
        result = ck2net::CharacterExtendFlagDays(character, name, days, outDays);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "ExtendFlagDays faulted (exception 0x%08lx) - nothing was changed",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

namespace {

// One explicit clean evaluation context for game-thread work outside a body, held until the
// managed caller closes it. The stack is thread_local because the scope is game-thread only.
constexpr int kMaxCharacterScopes = 8;
constexpr const char* kCharacterScopeKey = "Character.InScope";
#if defined(CK2NET_TEST_SEAMS)
int g_testCharacterScopeDestroys = 0;
#endif

struct CharacterScopeSession {
    alignas(16) unsigned char context[kScopeContextSize];
    char modId[ck2net::kModIdMax + 1];
    bool live;
};

thread_local CharacterScopeSession g_characterScopeSessions[kMaxCharacterScopes] = {};
thread_local CharacterScopeSession* g_characterScopeStack[kMaxCharacterScopes] = {};
thread_local int g_characterScopeDepth = 0;
std::atomic<std::uint32_t> g_characterScopeSerial{0};

std::int32_t CharacterScopeSeed() noexcept {
    std::uint32_t dateWord = 0;
    const void* world = nullptr;
    if (ck2net::CharacterWorld(world) && world != nullptr) {
        __try {
            dateWord = *reinterpret_cast<const std::uint32_t*>(
                static_cast<const unsigned char*>(world) + ck2net::kWorldDateOffset);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            dateWord = 0;
        }
    }
    const std::uint32_t serial =
        g_characterScopeSerial.fetch_add(1, std::memory_order_relaxed) + 1;
    return static_cast<std::int32_t>(dateWord + 0x9e3779b9u * serial);
}

}  // namespace

void* __cdecl TablePushCharacterScope(void* character, const char* modId) {
    const unsigned long gameThread = g_gameThreadId.load(std::memory_order_acquire);
    if (gameThread != 0 && gameThread != GetCurrentThreadId()) {
        Log(2, "Character.InScope: called off the game thread - no scope opened");
        return nullptr;
    }
    if (!g_scopeLinkWired || g_scopeLink.contextVtable == nullptr ||
        g_scopeLink.setCharacter == nullptr || g_scopeLink.destroyContext == nullptr) {
        Log(2, "Character.InScope: the scope engine is unavailable in this load - no scope "
               "opened");
        return nullptr;
    }
    if (character == nullptr || !ScopeLinkCharacterAlive(character)) {
        Log(2, "Character.InScope: the character is empty or not live - no scope opened");
        return nullptr;
    }
    if (g_characterScopeDepth >= kMaxCharacterScopes) {
        Log(2, "Character.InScope: nested scopes reached %d - no scope opened",
            kMaxCharacterScopes);
        return nullptr;
    }

    CharacterScopeSession* session = nullptr;
    for (int index = 0; index < kMaxCharacterScopes; ++index) {
        if (!g_characterScopeSessions[index].live) {
            session = &g_characterScopeSessions[index];
            break;
        }
    }
    if (session == nullptr) {
        Log(2, "Character.InScope: no free scope slot - no scope opened");
        return nullptr;
    }

    std::memset(session, 0, sizeof(*session));
    const char* mod = modId != nullptr && modId[0] != '\0' ? modId : "?";
    std::snprintf(session->modId, sizeof(session->modId), "%s", mod);
    if (!BuildRouteContext(session->context, character, CharacterScopeSeed())) {
        Log(2, "Character.InScope: the evaluation context could not be built in this load - no "
               "scope opened");
        return nullptr;
    }
    if (!Ck2NetClause_PushAttribution(session->modId, kCharacterScopeKey, character,
                                      session->context)) {
        ScopeLinkDestroyContext(session->context);
        Log(2, "Character.InScope: the attribution stack is full - no scope opened");
        return nullptr;
    }

    session->live = true;
    g_characterScopeStack[g_characterScopeDepth++] = session;
    return session;
}

void __cdecl TablePopCharacterScope(void* token) {
    if (token == nullptr) return;
    auto* session = static_cast<CharacterScopeSession*>(token);
    if (g_characterScopeDepth <= 0 ||
        g_characterScopeStack[g_characterScopeDepth - 1] != session || !session->live) {
        Log(2, "Character.InScope: Pop ignored a token that is not the active top scope");
        return;
    }

    --g_characterScopeDepth;
    g_characterScopeStack[g_characterScopeDepth] = nullptr;
    session->live = false;
    if (Ck2NetClause_PopAttribution() == 0) {
        Log(2, "Character.InScope: the attribution stack was empty on Pop");
    }
#if defined(CK2NET_TEST_SEAMS)
    ++g_testCharacterScopeDestroys;
#endif
    ScopeLinkDestroyContext(session->context);
}

int CharacterScopeDestroyCount() {
#if defined(CK2NET_TEST_SEAMS)
    return g_testCharacterScopeDestroys;
#else
    return 0;
#endif
}

}  // namespace ck2net_internal
