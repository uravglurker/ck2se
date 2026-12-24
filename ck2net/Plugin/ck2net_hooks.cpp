#include "ck2net_internal.h"

#include "ck2net_override_table.h"

#include <algorithm>
#include <memory>
#include <vector>

namespace ck2net_internal {


// The engine's push_back takes the value by pointer; the action module takes the value.
// Returns 1 only when the push ran, so the module never logs an append that did not happen.
int PushActionEvent(void* vector, void* event) {
    if (g_pushBack == nullptr) return 0;
    void* value = event;
    g_pushBack(vector, &value);
    return 1;
}

void* __cdecl ActionLookup(const char* name) {
    if (g_actionManagerFn == nullptr || g_actionLookupFn == nullptr || name == nullptr)
        return nullptr;
    void* manager = g_actionManagerFn();
    if (manager == nullptr)
        return nullptr;
    std::string key(name);
    return g_actionLookupFn(manager, &key);
}

// Install before bind; the launcher holds the game's primary thread, so no action can fire between.
bool BuildActionEngine() {
    g_actionWired = false;
    std::uintptr_t fire = 0;
    std::uintptr_t manager = 0;
    std::uintptr_t lookup = 0;
    if (!ResolveId(kIdActionFire, "the on_action fire entry", fire) ||
        !ResolveId(kIdActionManager, "the on_action manager", manager) ||
        !ResolveId(kIdActionLookup, "the on_action name lookup", lookup)) {
        Log(1, "the on_action hook is not resolvable - OnAction registers nothing");
        return false;
    }
    g_actionManagerFn = reinterpret_cast<ActionManagerFn>(manager);
    g_actionLookupFn = reinterpret_cast<ActionLookupFn>(lookup);

    if (!g_trampoline->InstallByID(g_handle, kIdActionFire,
                                   reinterpret_cast<void*>(&Ck2NetAction_Fire),
                                   &g_actionHook)) {
        Log(1, "the on_action detour at id %llu (0x1408ad280) was refused - OnAction "
               "registers nothing",
            static_cast<unsigned long long>(kIdActionFire));
        return false;
    }

    g_actionEngine = Ck2NetActionEngine{};
    g_actionEngine.version = CK2NET_ACTION_API_VERSION;
    g_actionEngine.lookup = &ActionLookup;
    g_actionEngine.resolveScope = &ResolveScope;
    g_actionEngine.log = &ClauseLog;
    g_actionEngine.pushBack = &PushActionEvent;
    g_actionEngine.original =
        reinterpret_cast<void (*)(void*, void*)>(g_actionHook.trampoline);
    if (Ck2NetAction_Initialize(&g_actionEngine) != CK2NET_ACTION_BOUND) {
        g_trampoline->Uninstall(g_handle, &g_actionHook);
        g_actionHook = ck2se::HookHandle{};
        Log(2, "the action module refused this engine - OnAction registers nothing");
        return false;
    }

    g_actionWired = true;
    Log(0, "detour installed: on_action fire 0x%llx (id %llu), trampoline %p",
        static_cast<unsigned long long>(fire),
        static_cast<unsigned long long>(kIdActionFire), g_actionHook.trampoline);
    return true;
}

bool BuildClauseEngine() {
    std::uintptr_t triggerVtable = 0;
    std::uintptr_t effectVtable = 0;
    std::uintptr_t triggerCtor = 0;
    std::uintptr_t effectCtor = 0;
    std::uintptr_t triggerBaseDtor = 0;
    std::uintptr_t effectBaseDtor = 0;
    std::uintptr_t triggerValueDtor = 0;
    std::uintptr_t stringAssign = 0;
    std::uintptr_t pushBack = 0;

    if (!ResolveId(kIdTriggerVtable, "the trigger vtable", triggerVtable) ||
        !ResolveId(kIdEffectVtable, "the effect vtable", effectVtable) ||
        !ResolveId(kIdTriggerCtor, "the trigger ctor", triggerCtor) ||
        !ResolveId(kIdEffectCtor, "the effect ctor", effectCtor) ||
        !ResolveId(kIdTriggerBaseDtor, "the trigger base dtor", triggerBaseDtor) ||
        !ResolveId(kIdEffectBaseDtor, "the effect base dtor", effectBaseDtor) ||
        !ResolveId(kIdTriggerValueDtor, "the trigger value dtor", triggerValueDtor) ||
        !ResolveId(kIdStringAssign, "std::string::assign", stringAssign)) {
        return false;
    }
    g_assign = reinterpret_cast<AssignFn>(stringAssign);

    std::uintptr_t customTooltipVtable = 0;
    std::uintptr_t hiddenTooltipVtable = 0;
    if (ResolveId(kIdCustomTooltipVtable, "the custom_tooltip vtable", customTooltipVtable))
        g_customTooltipVtable = reinterpret_cast<void*>(customTooltipVtable);
    if (ResolveId(kIdHiddenTooltipVtable, "the hidden_tooltip vtable", hiddenTooltipVtable))
        g_hiddenTooltipVtable = reinterpret_cast<void*>(hiddenTooltipVtable);
    std::uintptr_t triggerTooltipVtable = 0;
    std::uintptr_t triggerTooltipCtor = 0;
    if (ResolveId(kIdTriggerCustomTooltipVtable, "the trigger custom_tooltip vtable",
                  triggerTooltipVtable))
        g_triggerCustomTooltipVtable = reinterpret_cast<void*>(triggerTooltipVtable);
    if (ResolveId(kIdTriggerCustomTooltipCtor, "the trigger custom_tooltip base ctor",
                  triggerTooltipCtor))
        g_triggerCustomTooltipCtor =
            reinterpret_cast<TriggerTooltipCtorFn>(triggerTooltipCtor);

    if (ResolveId(kIdPushBack, "the children push_back", pushBack)) {
        g_pushBack = reinterpret_cast<PushBackFn>(pushBack);
    }

    g_engine = Ck2NetClauseEngine{};
    g_engine.version = CK2NET_CLAUSE_API_VERSION;
    g_engine.triggerVtable = reinterpret_cast<void**>(triggerVtable);
    g_engine.effectVtable = reinterpret_cast<void**>(effectVtable);
    g_engine.ctorTrigger = reinterpret_cast<void (*)(void*, void*, void*, void*)>(triggerCtor);
    g_engine.ctorEffect = reinterpret_cast<void (*)(void*, void*, void*, void*)>(effectCtor);
    g_engine.dtorValue = reinterpret_cast<void (*)(void*)>(triggerValueDtor);
    g_engine.dtorTriggerBase = reinterpret_cast<void (*)(void*)>(triggerBaseDtor);
    g_engine.dtorEffectBase = reinterpret_cast<void (*)(void*)>(effectBaseDtor);
    g_engine.resolveScope = &ResolveScope;
    g_engine.log = &ClauseLog;
    g_engine.resolveScopeValue = &ResolveScopeValue;

    if (Ck2NetClause_Initialize(&g_engine) != CK2NET_CLAUSE_BOUND) {
        Log(2, "the clause module refused this engine - no clause of ours can be built");
        return false;
    }
    Ck2NetClause_FillApi(&g_clauseApi);
    g_clause = &g_clauseApi;
    Log(0, "clause module ready: trigger ctor 0x%llx, vtable 0x%llx, %d byte base",
        static_cast<unsigned long long>(triggerCtor),
        static_cast<unsigned long long>(triggerVtable), 0xB8);
    return true;
}

// The id -> interned name array 0x141667590 holds 0x1fffe cells (0x141667590..0x141767580).
// 0x141667588 is only the static table's last id (0x140C37A40#L120-L123); a name interned at
// load sits above it, bounded only by the token space 0x1fffd (0x140C37D50#L64-L65).
constexpr std::uint32_t kTokenSpaceMaxId = 0x1fffd;

int __cdecl Tier2KeyName(unsigned int id, char* buffer, std::size_t capacity) {
    if (buffer == nullptr || capacity == 0) return -1;
    buffer[0] = '\0';
    if (g_tier2NameArray == 0) return -1;
    if (id > kTokenSpaceMaxId) return -1;
    __try {
        const auto* cells = reinterpret_cast<const std::uintptr_t*>(g_tier2NameArray);
        const std::uintptr_t cell = cells[id];
        if (cell == 0) return -1;
// MSVC std::string: size at +0x10, capacity at +0x18; capacity >= 16 puts the buffer at +0.
        const auto* bytes = reinterpret_cast<const unsigned char*>(cell);
        const std::size_t size = *reinterpret_cast<const std::size_t*>(bytes + 0x10);
        const std::size_t stringCapacity = *reinterpret_cast<const std::size_t*>(bytes + 0x18);
        const char* text = stringCapacity < 0x10 ? reinterpret_cast<const char*>(bytes)
                                                 : *reinterpret_cast<const char* const*>(bytes);
        if (text == nullptr || size == 0) return -1;
        std::size_t length = size;
        if (length >= capacity) length = capacity - 1;
        std::memcpy(buffer, text, length);
        buffer[length] = '\0';
        return static_cast<int>(length);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        buffer[0] = '\0';
        return -1;
    }
}

bool BuildTier2Engine() {
    g_tier2Wired = false;
    std::uintptr_t triggerVtable = 0;
    std::uintptr_t effectVtable = 0;
    std::uintptr_t contextVtable = 0;
    std::uintptr_t triggerCtor = 0;
    std::uintptr_t effectCtor = 0;
    std::uintptr_t parseTrigger = 0;
    std::uintptr_t parseEffect = 0;
    std::uintptr_t alloc = 0;
    std::uintptr_t freeFn = 0;
    std::uintptr_t assign = 0;
    std::uintptr_t cloneContext = 0;
    std::uintptr_t destroyContext = 0;
    std::uintptr_t setCharacter = 0;
    std::uintptr_t nameArray = 0;
    std::uintptr_t nameMax = 0;
    std::uintptr_t scriptedTriggerTable = 0;
    std::uintptr_t scriptedTriggerFind = 0;
    std::uintptr_t scriptedTriggerVtable = 0;
    std::uintptr_t scriptedTriggerEvaluate = 0;
    std::uintptr_t scriptedEffectTable = 0;
    std::uintptr_t scriptedEffectFind = 0;
    std::uintptr_t scriptedEffectVtable = 0;
    std::uintptr_t scriptedEffectExecute = 0;
    std::uintptr_t scriptedTechCount = 0;
    std::uintptr_t scriptedTechRecord = 0;
    std::uintptr_t scriptedNameEquals = 0;
    std::uintptr_t scriptedTraitFind = 0;
    std::uintptr_t scriptedTraitRegistry = 0;

    const bool haveTriggerVtable =
        ResolveId(kIdTier2TriggerVtable, "the tier 2 trigger text vtable", triggerVtable);
    const bool haveEffectVtable =
        ResolveId(kIdTier2EffectVtable, "the tier 2 effect text vtable", effectVtable);
    const bool haveContextVtable =
        ResolveId(kIdScopeContextVtable, "the context vtable", contextVtable);
    const bool haveTriggerCtor =
        ResolveId(kIdTier2TriggerCtor, "the clause base ctor", triggerCtor);
    const bool haveEffectCtor = ResolveId(kIdEffectCtor, "the effect base ctor", effectCtor);
    const bool haveParseTrigger =
        ResolveId(kIdTier2ParseTrigger, "the trigger parse entry", parseTrigger);
    const bool haveParseEffect =
        ResolveId(kIdTier2ParseEffect, "the effect parse entry", parseEffect);
    const bool haveAlloc = ResolveId(kIdDecisionAlloc, "the engine allocator", alloc);
    const bool haveFree = ResolveId(kIdDecisionFree, "the engine free", freeFn);
    const bool haveAssign = ResolveId(kIdStringAssign, "std::string::assign", assign);
    const bool haveClone = ResolveId(kIdScopeCloneContext, "the context clone", cloneContext);
    const bool haveDestroy =
        ResolveId(kIdScopeDestroyContext, "the context destructor", destroyContext);
    const bool haveSetCharacter =
        ResolveId(kIdScopeSetCharacter, "the context character setter", setCharacter);
    const bool haveNameArray =
        ResolveId(kIdTier2NameArray, "the token id -> name array", nameArray);
    const bool haveNameMax =
        ResolveId(kIdTier2NameMax, "the token id -> name maximum", nameMax);

// A vtable without its slot entry (or the reverse) counts as the whole side missing.
    const bool haveScriptedTriggerTable =
        ResolveId(kIdScriptedTriggerTable, "the scripted-trigger table", scriptedTriggerTable);
    const bool haveScriptedTriggerFind =
        ResolveId(kIdScriptedTriggerFind, "the scripted-trigger name lookup", scriptedTriggerFind);
    const bool haveScriptedTriggerVtable = ResolveId(kIdScriptedTriggerVtable,
                                                     "the scripted-trigger definition vtable",
                                                     scriptedTriggerVtable);
    const bool haveScriptedTriggerEvaluate = ResolveId(
        kIdScriptedTriggerEvaluate, "the scripted-trigger definition evaluate", scriptedTriggerEvaluate);
    const bool haveScriptedEffectTable =
        ResolveId(kIdScriptedEffectTable, "the scripted-effect table", scriptedEffectTable);
    const bool haveScriptedEffectFind =
        ResolveId(kIdScriptedEffectFind, "the scripted-effect name lookup", scriptedEffectFind);
    const bool haveScriptedEffectVtable = ResolveId(kIdScriptedEffectVtable,
                                                    "the scripted-effect definition vtable",
                                                    scriptedEffectVtable);
    const bool haveScriptedEffectExecute = ResolveId(
        kIdScriptedEffectExecute, "the scripted-effect definition execute", scriptedEffectExecute);
    const bool haveScriptedTechCount =
        ResolveId(kIdScriptedTechCount, "the technology record count", scriptedTechCount);
    const bool haveScriptedTechRecord =
        ResolveId(kIdScriptedTechRecord, "the technology record", scriptedTechRecord);
    const bool haveScriptedNameEquals = ResolveId(
        kIdScriptedNameEquals, "the std::string / C-string compare", scriptedNameEquals);
    const bool haveScriptedTraitFind =
        ResolveId(kIdScriptedTraitFind, "the trait registry finder", scriptedTraitFind);
    const bool haveScriptedTraitRegistry =
        ResolveId(kIdScriptedTraitRegistry, "the trait registry cell", scriptedTraitRegistry);
// A missing precedence row would make the fast path guess, so that side stays off.
    const bool scriptedTraitPrecedence = haveScriptedTraitFind && haveScriptedTraitRegistry;
    const bool scriptedTechPrecedence =
        haveScriptedTechCount && haveScriptedTechRecord && haveScriptedNameEquals;
    const bool scriptedTriggerNames = haveScriptedTriggerTable && haveScriptedTriggerFind &&
                                      haveScriptedTriggerVtable && haveScriptedTriggerEvaluate &&
                                      scriptedTraitPrecedence && scriptedTechPrecedence;
    const bool scriptedEffectNames = haveScriptedEffectTable && haveScriptedEffectFind &&
                                     haveScriptedEffectVtable && haveScriptedEffectExecute &&
                                     scriptedTraitPrecedence;

    if (!haveTriggerVtable || !haveEffectVtable || !haveContextVtable || !haveTriggerCtor ||
        !haveEffectCtor || !haveParseTrigger || !haveParseEffect || !haveAlloc || !haveFree ||
        !haveAssign || !haveClone || !haveDestroy || !haveSetCharacter) {
        Log(2, "Tier 2 Check/Do are disabled in this load: an address the recipe rests on did "
               "not resolve above, so no text is parsed");
        return false;
    }

    g_tier2Engine = Ck2NetTier2Engine{};
    g_tier2Engine.version = CK2NET_TIER2_API_VERSION;
    g_tier2Engine.triggerVtable = reinterpret_cast<void**>(triggerVtable);
    g_tier2Engine.effectVtable = reinterpret_cast<void**>(effectVtable);
    g_tier2Engine.contextVtable = reinterpret_cast<void**>(contextVtable);
    g_tier2Engine.ctorTrigger =
        reinterpret_cast<void (*)(void*, int)>(triggerCtor);
    g_tier2Engine.ctorEffect =
        reinterpret_cast<void (*)(void*, void*, void*, void*)>(effectCtor);
    g_tier2Engine.parseTrigger = reinterpret_cast<void (*)(void*)>(parseTrigger);
    g_tier2Engine.parseEffect = reinterpret_cast<void (*)(void*)>(parseEffect);
    g_tier2Engine.alloc = reinterpret_cast<void* (*)(std::size_t)>(alloc);
    g_tier2Engine.free = reinterpret_cast<void (*)(void*)>(freeFn);
    g_tier2Engine.assignString =
        reinterpret_cast<void* (*)(void*, const void*, std::size_t)>(assign);
    g_tier2Engine.cloneContext =
        reinterpret_cast<void (*)(void*, const void*, int)>(cloneContext);
    g_tier2Engine.destroyContext = reinterpret_cast<void (*)(void*)>(destroyContext);
    g_tier2Engine.setCharacter = reinterpret_cast<void (*)(void*, void*)>(setCharacter);
    g_tier2Engine.scriptedTriggerTable =
        scriptedTriggerNames ? reinterpret_cast<void* (*)(void)>(scriptedTriggerTable) : nullptr;
    g_tier2Engine.scriptedTriggerByName =
        scriptedTriggerNames ? reinterpret_cast<void* (*)(void*, void*)>(scriptedTriggerFind)
                             : nullptr;
    g_tier2Engine.scriptedTriggerVtable =
        scriptedTriggerNames ? reinterpret_cast<void**>(scriptedTriggerVtable) : nullptr;
    g_tier2Engine.evaluateStoredTrigger =
        scriptedTriggerNames ? reinterpret_cast<void (*)(void*, void*)>(scriptedTriggerEvaluate)
                             : nullptr;
    g_tier2Engine.scriptedEffectTable =
        scriptedEffectNames ? reinterpret_cast<void* (*)(void)>(scriptedEffectTable) : nullptr;
    g_tier2Engine.scriptedEffectByName =
        scriptedEffectNames ? reinterpret_cast<void* (*)(void*, void*)>(scriptedEffectFind)
                            : nullptr;
    g_tier2Engine.scriptedEffectVtable =
        scriptedEffectNames ? reinterpret_cast<void**>(scriptedEffectVtable) : nullptr;
    g_tier2Engine.executeStoredEffect =
        scriptedEffectNames ? reinterpret_cast<void (*)(void*, void*)>(scriptedEffectExecute)
                            : nullptr;
    g_tier2Engine.technologyCount =
        scriptedTechPrecedence ? reinterpret_cast<unsigned int (*)(void)>(scriptedTechCount)
                               : nullptr;
    g_tier2Engine.technologyAt =
        scriptedTechPrecedence ? reinterpret_cast<void* (*)(unsigned int)>(scriptedTechRecord)
                               : nullptr;
    g_tier2Engine.nameEquals =
        scriptedTechPrecedence
            ? reinterpret_cast<unsigned char (*)(void*, const char*)>(scriptedNameEquals)
            : nullptr;
    g_tier2Engine.traitRegistryCell =
        scriptedTraitPrecedence ? reinterpret_cast<void**>(scriptedTraitRegistry) : nullptr;
    g_tier2Engine.traitFind =
        scriptedTraitPrecedence ? reinterpret_cast<void* (*)(void*, void*)>(scriptedTraitFind)
                                : nullptr;
    g_tier2NameArray = haveNameArray ? nameArray : 0;
    g_tier2NameMax = haveNameMax ? nameMax : 0;
    g_tier2Engine.keyName = g_tier2NameArray != 0 ? &Tier2KeyName : nullptr;
    g_tier2Engine.log = &ClauseLog;

    if (Ck2NetTier2_Initialize(&g_tier2Engine) != CK2NET_TIER2_BOUND) {
        Log(2, "the tier 2 module refused this engine - Check answers false and Do does "
               "nothing in this load");
        return false;
    }
    g_tier2Wired = true;
    Log(0, "tier 2 engine ready: trigger parse 0x%llx, effect parse 0x%llx, 0x80 byte text "
           "owners, one parse per call, key telemetry %s; named checks %s / named effects %s",
        static_cast<unsigned long long>(parseTrigger),
        static_cast<unsigned long long>(parseEffect),
        g_tier2Engine.keyName != nullptr ? "on" : "off (the name array did not resolve)",
        scriptedTriggerNames ? "on" : "off (a scripted-trigger row did not resolve)",
        scriptedEffectNames ? "on" : "off (a scripted-effect row did not resolve)");
    return true;
}

using CreatorFn = void* (__fastcall*)(void*, char, void*, void*);

void* __cdecl OriginalCreator(void* context, char topLevel, void* arg2, void* arg3) {
    return ck2se::hook_original<CreatorFn>(g_creatorHook)(context, topLevel, arg2, arg3);
}

using EffectFactoryFn = void(__fastcall*)(void*, void*, int);

void __cdecl OriginalEffectFactory(void* block, void* context, int id) {
    ck2se::hook_original<EffectFactoryFn>(g_effectHook)(block, context, id);
}


// Null when the statement has no '=', so a missing value is not read as the stepper's synthesized 0.
const void* ValueTokenOf(void* context) {
    if (context == nullptr) return nullptr;
    const auto* bytes = static_cast<const unsigned char*>(context);
    const std::int32_t operatorKind =
        *reinterpret_cast<const std::int32_t*>(bytes + kOperatorTokenOffset);
    return operatorKind == kEqualsTokenKind ? bytes + ck2net::kValueTokenOffset : nullptr;
}

// ctorArgs[0] is the key token pointer, not an integer: 0xffffffff here would be dereferenced.
void* MakeClause(void* /*user*/, const ck2net::Key& key, void* context, char /*topLevel*/) {
    if (g_clause == nullptr) return nullptr;

    Ck2NetClauseInit init{};
    init.shape = CK2NET_CLAUSE_TRIGGER;
    init.body = key.body;
    init.state = key.state;
    init.releaseState = key.releaseState;
    init.modId = key.source;
    init.key = key.text;
    init.valueKind = key.valueKind;
    init.valueToken = ValueTokenOf(context);
    init.ctorArgs[0] = static_cast<unsigned char*>(context) + ck2net::kTokenOffset;
    init.ctorArgs[1] = nullptr;
    init.ctorArgs[2] = nullptr;

    void* clause = g_clause->create(&init, &g_engine);
    if (clause == nullptr) return nullptr;

    auto* bytes = static_cast<unsigned char*>(clause);
    if (g_assign != nullptr) {
        g_assign(bytes + kClauseNameOffset, key.text, std::strlen(key.text));
    }
    *reinterpret_cast<std::uint32_t*>(bytes + kClauseKeyIdOffset) =
        static_cast<std::uint32_t>(ck2net::kUnknownWordKind);
    return clause;
}

// The tail is not optional: without it the parent cursor parses the body and its '}' closes the parent early.
// RHS '{' -> slot 3 (cursor driver), anything else -> slot 7 with ctx+0x438; slot 3 on a scalar steals the next statement.
// Parse into the object before pushing it into the parent: a fault then leaves no half-parsed child.
bool MakeEffect(void* /*user*/, const ck2net::Key& key, void* block, void* context, int id) {
    if (g_clause == nullptr || g_pushBack == nullptr || block == nullptr || context == nullptr) {
        return false;
    }

    Ck2NetClauseInit init{};
    init.shape = CK2NET_CLAUSE_EFFECT;
    init.body = key.body;
    init.state = key.state;
    init.releaseState = key.releaseState;
    init.value = nullptr;  // no value of its own: a declared value comes from the token
    init.modId = key.source;
    init.key = key.text;
    init.valueKind = key.valueKind;
    init.valueToken = ValueTokenOf(context);
    init.ctorArgs[0] = nullptr;
    init.ctorArgs[1] = nullptr;
    init.ctorArgs[2] = nullptr;

    void* clause = g_clause->create(&init, &g_engine);
    if (clause == nullptr) return false;

    auto* bytes = static_cast<unsigned char*>(clause);
    void** vtable = *static_cast<void***>(clause);
    const std::int32_t rhsKind = *reinterpret_cast<const std::int32_t*>(
        static_cast<unsigned char*>(context) + ck2net::kValueTokenOffset);
    if (rhsKind == kBlockTokenKind) {
        auto cursor = reinterpret_cast<void(__cdecl*)(void*, void*)>(vtable[3]);
        cursor(clause, context);
    } else {
        auto setValue = reinterpret_cast<void(__cdecl*)(void*, void*)>(vtable[7]);
        setValue(clause, static_cast<unsigned char*>(context) + ck2net::kValueTokenOffset);
    }

    if (*reinterpret_cast<std::uint32_t*>(bytes + kClauseEffectIdOffset) != kValidationEffectId) {
        *reinterpret_cast<std::uint32_t*>(bytes + kClauseEffectIdOffset) =
            static_cast<std::uint32_t>(id);
    }

    void* value = clause;
    g_pushBack(static_cast<unsigned char*>(block) + kBlockChildrenOffset, &value);
    return true;
}

// The by-name path: a word captured before Configure is resolved when its raw-text owner evaluates.

constexpr std::size_t kTextSaidMax = 32;
struct TextSaidRecord {
    void* clause = nullptr;
    unsigned flags = 0;
};
TextSaidRecord g_textSaid[kTextSaidMax];
std::size_t g_textSaidNext = 0;

unsigned* TextSaidFlags(void* clause) {
    if (clause == nullptr) return nullptr;
    for (TextSaidRecord& record : g_textSaid) {
        if (record.clause == clause) return &record.flags;
    }
    TextSaidRecord& record = g_textSaid[g_textSaidNext];
    g_textSaidNext = (g_textSaidNext + 1) % kTextSaidMax;
    record.clause = clause;
    record.flags = 0;
    return &record.flags;
}

constexpr std::size_t kMismatchSaidMax = 64;
struct MismatchSaidRecord {
    const void* keyText = nullptr;
    int form = 0;
};
MismatchSaidRecord g_mismatchSaid[kMismatchSaidMax];
std::size_t g_mismatchSaidNext = 0;

bool MismatchAlreadySaid(const ck2net::Key& key, int form) {
    for (const MismatchSaidRecord& record : g_mismatchSaid) {
        if (record.keyText == key.text && record.form == form) return true;
    }
    MismatchSaidRecord& record = g_mismatchSaid[g_mismatchSaidNext];
    g_mismatchSaidNext = (g_mismatchSaidNext + 1) % kMismatchSaidMax;
    record.keyText = key.text;
    record.form = form;
    return false;
}

const char* CapturedFormName(int valueKind, ck2net::CapturedStatement::Form form) {
    using Form = ck2net::CapturedStatement::Form;
    switch (form) {
        case Form::None: return "unreadable text";
        case Form::Missing: return "no '= <value>'";
        case Form::Block: return "a block";
        case Form::Number: return "a number";
        case Form::Bool: return "yes or no";
        case Form::Text: return valueKind == CK2NET_VALUE_SCOPE ? "a word" : "a string";
        case Form::UnsupportedOperator: return "an operator other than '='";
    }
    return "another token";
}

void ReportTextValueMismatch(void* /*clause*/, const ck2net::Key& key,
                             const ck2net::CapturedStatement& statement, bool trigger) {
    if (MismatchAlreadySaid(key, static_cast<int>(statement.form))) return;
    if (statement.form == ck2net::CapturedStatement::Form::UnsupportedOperator) {
        Log(2,
            "ck2net: %s mod=%s key=%s declares value kind %d and the captured script wrote "
            "the operator '%.*s' - only '=' is accepted for a ck2net key, %s",
            trigger ? "trigger" : "effect", key.source, key.text, key.valueKind,
            static_cast<int>(statement.operatorLength),
            statement.operatorText != nullptr ? statement.operatorText : "?",
            trigger ? "answering false" : "skipped");
        return;
    }
    Log(2,
        "ck2net: %s mod=%s key=%s declares value kind %d and the captured script wrote %s"
        " - not delivered, %s",
        trigger ? "trigger" : "effect", key.source, key.text, key.valueKind,
        CapturedFormName(key.valueKind, statement.form),
        trigger ? "answering false" : "skipped");
}

int __cdecl ResolveTextScopeWord(void*, void* clause, void* scope, const char* word,
                                 void** outObject, unsigned* reportedFlags) {
    if (outObject != nullptr) *outObject = nullptr;
    int kind = 0;
    unsigned* flags = reportedFlags != nullptr ? reportedFlags : TextSaidFlags(clause);
    return ResolveScopeValueByName(scope, word, CK2NET_SCOPE_KIND_CHARACTER, outObject,
                                   &kind, flags);
}

unsigned char __cdecl InvokeTextTrigger(void*, void* clause, const ck2net::Key& key,
                                        const ck2net::CapturedStatement& statement,
                                        void* context) {
    void* scope = g_engine.resolveScope != nullptr ? g_engine.resolveScope(context) : nullptr;
    unsigned char answer = 0;
    const int ran = Ck2NetClause_InvokeText(
        CK2NET_CLAUSE_TRIGGER, key.body, key.state, key.source, key.text, key.valueKind,
        static_cast<int>(statement.form), statement.value, statement.valueLength,
        statement.saysNo ? 1 : 0, &ResolveTextScopeWord, nullptr, clause, scope, context,
        &answer);
    if (ran == 2) {
        ReportTextValueMismatch(clause, key, statement, true);
        return 0;
    }
    return answer;
}

void __cdecl InvokeTextEffect(void*, void* clause, const ck2net::Key& key,
                              const ck2net::CapturedStatement& statement, void* context) {
    void* scope = g_engine.resolveScope != nullptr ? g_engine.resolveScope(context) : nullptr;
    unsigned char ignored = 0;
    const int ran = Ck2NetClause_InvokeText(
        CK2NET_CLAUSE_EFFECT, key.body, key.state, key.source, key.text, key.valueKind,
        static_cast<int>(statement.form), statement.value, statement.valueLength,
        statement.saysNo ? 1 : 0, &ResolveTextScopeWord, nullptr, clause, scope, context,
        &ignored);
    if (ran == 2) {
        ReportTextValueMismatch(clause, key, statement, false);
        return;
    }
    // The owner was built for an unknown word, so its child vector is empty and the walk runs nothing.
    if (ran == 1 && g_originalTextEffect != nullptr) g_originalTextEffect(clause, context);
}

// ---- Overriding a key the engine or a .txt mod already owns ------------------------------
//
// Shape A, patch-the-class: an override names a key; the census row supplies the CK2AL id of
// the clause class its arm builds (or the scripted-trigger/effect table confirms a scripted
// key, whose clause class is fixed). One plugin-owned copy of that class vtable is taken per
// class and its Evaluate (slot 6) / Execute (slot 12) slot patched with a detour. Adoption
// fills the clause's +0x30 key name when the parse left it empty (the engine's own assert path
// writes the same field) and records the clause; registration switches every recorded clause
// of that class to the copy, and later clauses are switched as they are adopted. The detour
// reads the clause's word at +0x30 once per evaluation: a matching overridden key runs the
// mod body (replace) or runs it around the saved original slot (wrap); every other clause of
// that class calls the original slot. No allocation and no lock on the evaluation path.

namespace override_detail {

constexpr std::size_t kMaxVtableSlots = 17;
constexpr std::size_t kSlotEvaluate = 6;
constexpr std::size_t kSlotExecute = 12;
constexpr std::size_t kClauseNameSizeOffset = 0x40; // std::string at +0x30: size at +0x40
constexpr std::size_t kClauseNameCapacityOffset = 0x48;

struct OverrideEntry {
    char key[ck2net::kKeyTextMax + 1];
    char modId[ck2net::kModIdMax + 1];
    int shape = 0;
    int wrap = 0;
    void* body = nullptr;
    void* state = nullptr;
    int patch = -1;
};

struct ClassPatch {
    int shape = 0;
    void* engineVtable = nullptr;
    void* original = nullptr;
    void* slots[kMaxVtableSlots] = {};
    std::vector<int> overrideIndices;
    bool inUse = false;
};

struct SeenClause {
    void* clause = nullptr;
    void* originalVtable = nullptr;
    int shape = 0;
};

struct OriginalFrame {
    unsigned char (__cdecl* trigger)(void*, void*) = nullptr;
    void (__cdecl* effect)(void*, void*) = nullptr;
    void* self = nullptr;
    void* context = nullptr;
};

// A clause holds &patch.slots[0] as its vtable, so each ClassPatch sits at a fixed heap address
// for the life of the load; override entries are only reached by index.
std::vector<OverrideEntry> g_overrides;
std::vector<std::unique_ptr<ClassPatch>> g_patches;
// The engine parses script files on parallel threads, so clause adoption reaches this tracker
// from several threads at once; registration reads it on the game thread.
std::vector<SeenClause> g_seenClauses;
SRWLOCK g_seenClauseLock = SRWLOCK_INIT;
bool g_seenGrowWarned = false;
bool g_originalFailureWarned = false;
std::vector<void*> g_targetVtables;
thread_local OriginalFrame g_originalFrame;
thread_local int g_originalDepth = 0;

std::uintptr_t LookupQuiet(std::uint64_t id) {
    if (g_addressLibrary == nullptr || g_addressLibrary->LookupByID == nullptr ||
        g_addressLibrary->interfaceVersion < 1)
        return 0;
    __try {
        return g_addressLibrary->LookupByID(id);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}

bool IsTargetVtable(void* vtable) {
    return std::binary_search(g_targetVtables.begin(), g_targetVtables.end(), vtable);
}

ClassPatch* FindPatchForSelf(void* self, int shape) {
    if (self == nullptr) return nullptr;
    void* vtable = nullptr;
    __try {
        vtable = *static_cast<void**>(self);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
    for (const std::unique_ptr<ClassPatch>& held : g_patches) {
        ClassPatch& patch = *held;
        if (patch.inUse && patch.shape == shape &&
            static_cast<void*>(&patch.slots[0]) == vtable)
            return &patch;
    }
    return nullptr;
}

ClassPatch* FindPatchForEngineVtable(void* vtable, int shape) {
    for (const std::unique_ptr<ClassPatch>& held : g_patches) {
        ClassPatch& patch = *held;
        if (patch.inUse && patch.shape == shape && patch.engineVtable == vtable)
            return &patch;
    }
    return nullptr;
}

bool ReadClauseWord(void* self, const char*& text, std::size_t& length) noexcept {
    text = nullptr;
    length = 0;
    if (self == nullptr) return false;
    const auto* bytes = static_cast<const unsigned char*>(self);
    __try {
        std::size_t size = 0;
        std::size_t capacity = 0;
        std::memcpy(&size, bytes + kClauseNameSizeOffset, sizeof(size));
        std::memcpy(&capacity, bytes + kClauseNameCapacityOffset, sizeof(capacity));
        if (size == 0 || size > ck2net::kKeyTextMax || capacity < size) return false;
        const char* data = nullptr;
        if (capacity < 0x10) {
            data = reinterpret_cast<const char*>(bytes + kClauseNameOffset);
        } else {
            std::memcpy(&data, bytes + kClauseNameOffset, sizeof(data));
        }
        if (data == nullptr) return false;
        volatile const char last = data[size - 1];
        (void)last;
        text = data;
        length = size;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        text = nullptr;
        length = 0;
        return false;
    }
    return true;
}

const ck2net::OverrideClassRow* FindOverrideRow(const char* key) noexcept {
    int low = 0;
    int high = ck2net::kOverrideClassCount - 1;
    while (low <= high) {
        const int middle = low + (high - low) / 2;
        const int order = std::strcmp(ck2net::kOverrideClasses[middle].key, key);
        if (order == 0) return &ck2net::kOverrideClasses[middle];
        if (order < 0)
            low = middle + 1;
        else
            high = middle - 1;
    }
    return nullptr;
}

bool ResolveOverrideClass(const char* key, int shape, void** outVtable,
                          unsigned long long* outClassId, const char** why) {
    unsigned int classId = 0;
    const ck2net::OverrideClassRow* row = FindOverrideRow(key);
    if (row != nullptr) {
        classId = shape == CK2NET_CLAUSE_TRIGGER ? row->triggerClassId : row->effectClassId;
        if (classId == 0) {
            *why = "the dispatch census resolves no single clause class for this key on this side";
            return false;
        }
    } else {
        const int scripted = Ck2NetTier2_IsScriptedKey(key, shape == CK2NET_CLAUSE_EFFECT ? 1 : 0);
        if (scripted != 1) {
            *why = scripted < 0
                       ? "the scripted-trigger/effect table lookup is unavailable or faulted"
                       : "the key is neither a census clause arm nor a loaded scripted trigger/effect";
            return false;
        }
        classId = shape == CK2NET_CLAUSE_TRIGGER
                      ? static_cast<unsigned int>(kIdScriptedTriggerClauseVtable)
                      : static_cast<unsigned int>(kIdScriptedEffectClauseVtable);
    }

    const std::uintptr_t address = LookupQuiet(classId);
    if (address == 0) {
        *why = "the class vtable id did not resolve through CK2AL";
        return false;
    }
    *outVtable = reinterpret_cast<void*>(address);
    *outClassId = classId;
    return true;
}

void RecordSeenClause(void* clause, void* vtable, int shape) {
    AcquireSRWLockExclusive(&g_seenClauseLock);
    if (g_seenClauses.size() == g_seenClauses.capacity()) {
        const std::size_t grown =
            g_seenClauses.capacity() == 0 ? 64 : g_seenClauses.capacity() * 2;
        try {
            g_seenClauses.reserve(grown);
        } catch (...) {
            if (!g_seenGrowWarned) {
                g_seenGrowWarned = true;
                Log(1, "override: clause tracker could not grow past %zu entries - later clauses "
                       "of an overridden class keep the engine vtable",
                    g_seenClauses.size());
            }
            ReleaseSRWLockExclusive(&g_seenClauseLock);
            return;
        }
    }
    g_seenClauses.push_back(SeenClause{clause, vtable, shape});
    ReleaseSRWLockExclusive(&g_seenClauseLock);
}

void AdoptEngineClause(void* clause, void* context, int shape) {
    if (clause == nullptr) return;
    void* vtable = nullptr;
    __try {
        vtable = *static_cast<void**>(clause);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    if (!IsTargetVtable(vtable)) return;

    char word[ck2net::kTokenTextMax];
    word[0] = '\0';
    if (context != nullptr) {
        ck2net::Token token;
        if (ck2net::ReadToken(context, token)) {
            std::memcpy(word, token.text, sizeof(word));
            word[sizeof(word) - 1] = '\0';
        }
    }
    if (word[0] != '\0' && g_assign != nullptr) {
        __try {
            auto* bytes = static_cast<unsigned char*>(clause);
            std::size_t currentSize = 0;
            std::memcpy(&currentSize, bytes + kClauseNameSizeOffset, sizeof(currentSize));
            if (currentSize == 0)
                g_assign(bytes + kClauseNameOffset, word, std::strlen(word));
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

    ClassPatch* patch = FindPatchForEngineVtable(vtable, shape);
    if (patch != nullptr) {
        __try {
            if (*static_cast<void**>(clause) == vtable)
                *static_cast<void**>(clause) = static_cast<void*>(&patch->slots[0]);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }

    RecordSeenClause(clause, vtable, shape);
}

bool MatchOverride(ClassPatch* patch, int shape, const char* word, std::size_t length,
                   std::size_t& outIndex) {
    for (const int index : patch->overrideIndices) {
        if (index < 0 || static_cast<std::size_t>(index) >= g_overrides.size()) continue;
        const OverrideEntry& entry = g_overrides[index];
        if (entry.shape != shape) continue;
        if (std::strlen(entry.key) != length) continue;
        if (std::memcmp(entry.key, word, length) == 0) {
            outIndex = static_cast<std::size_t>(index);
            return true;
        }
    }
    return false;
}

void InvokeOverrideEntry(ClassPatch* patch, std::size_t index, int shape, void* self,
                         void* context, unsigned char& answer) {
    const OverrideEntry& entry = g_overrides[index];
    const OriginalFrame savedFrame = g_originalFrame;
    const int savedDepth = g_originalDepth;
    if (entry.wrap != 0) {
        g_originalFrame = OriginalFrame{};
        if (shape == CK2NET_CLAUSE_TRIGGER) {
            g_originalFrame.trigger =
                reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(patch->original);
        } else {
            g_originalFrame.effect =
                reinterpret_cast<void(__cdecl*)(void*, void*)>(patch->original);
        }
        g_originalFrame.self = self;
        g_originalFrame.context = context;
        g_originalDepth = 1;
    } else {
        g_originalFrame = OriginalFrame{};
        g_originalDepth = 0;
    }
    answer = 0;
    Ck2NetClause_InvokeOverride(shape, entry.body, entry.state, entry.modId, entry.key, context,
                                &answer);
    g_originalFrame = savedFrame;
    g_originalDepth = savedDepth;
}

unsigned char __cdecl TriggerOverrideEvaluateHook(void* self, void* context) {
    ClassPatch* patch = FindPatchForSelf(self, CK2NET_CLAUSE_TRIGGER);
    if (patch == nullptr) return 0;

    const char* word = nullptr;
    std::size_t length = 0;
    if (ReadClauseWord(self, word, length)) {
        std::size_t index = 0;
        if (MatchOverride(patch, CK2NET_CLAUSE_TRIGGER, word, length, index)) {
            unsigned char answer = 0;
            InvokeOverrideEntry(patch, index, CK2NET_CLAUSE_TRIGGER, self, context, answer);
            return answer;
        }
    }

    auto original = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(patch->original);
    return original != nullptr ? original(self, context) : 0;
}

void __cdecl EffectOverrideExecuteHook(void* self, void* context) {
    ClassPatch* patch = FindPatchForSelf(self, CK2NET_CLAUSE_EFFECT);
    if (patch == nullptr) return;

    const char* word = nullptr;
    std::size_t length = 0;
    if (ReadClauseWord(self, word, length)) {
        std::size_t index = 0;
        if (MatchOverride(patch, CK2NET_CLAUSE_EFFECT, word, length, index)) {
            unsigned char answer = 0;
            InvokeOverrideEntry(patch, index, CK2NET_CLAUSE_EFFECT, self, context, answer);
            return;
        }
    }

    auto original = reinterpret_cast<void(__cdecl*)(void*, void*)>(patch->original);
    if (original != nullptr) original(self, context);
}

bool CopyVtableSlots(void* engineVtable, std::size_t slotCount, void* out[kMaxVtableSlots]) {
    bool copied = false;
    __try {
        auto* source = reinterpret_cast<void**>(engineVtable);
        for (std::size_t slot = 0; slot < slotCount && slot < kMaxVtableSlots; ++slot)
            out[slot] = source[slot];
        copied = true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        copied = false;
    }
    return copied;
}

int SwitchSeenClauses(int shape, void* engineVtable, void* patchedVtable) {
    AcquireSRWLockShared(&g_seenClauseLock);
    int switched = 0;
    for (SeenClause& seen : g_seenClauses) {
        if (seen.clause == nullptr || seen.shape != shape ||
            seen.originalVtable != engineVtable)
            continue;
        __try {
            if (*static_cast<void**>(seen.clause) == engineVtable) {
                *static_cast<void**>(seen.clause) = patchedVtable;
                ++switched;
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    ReleaseSRWLockShared(&g_seenClauseLock);
    return switched;
}

}  // namespace override_detail

bool BuildOverrideClassIndex() {
    using namespace override_detail;
    g_overrides.clear();
    g_patches.clear();
    AcquireSRWLockExclusive(&g_seenClauseLock);
    g_seenClauses.clear();
    g_seenGrowWarned = false;
    ReleaseSRWLockExclusive(&g_seenClauseLock);
    g_originalFailureWarned = false;
    g_originalFrame = OriginalFrame{};
    g_originalDepth = 0;
    g_targetVtables.clear();
    for (int index = 0; index < ck2net::kOverrideClassCount; ++index) {
        const ck2net::OverrideClassRow& row = ck2net::kOverrideClasses[index];
        if (row.triggerClassId != 0) {
            const std::uintptr_t address = LookupQuiet(row.triggerClassId);
            if (address != 0) g_targetVtables.push_back(reinterpret_cast<void*>(address));
        }
        if (row.effectClassId != 0) {
            const std::uintptr_t address = LookupQuiet(row.effectClassId);
            if (address != 0) g_targetVtables.push_back(reinterpret_cast<void*>(address));
        }
    }
    const std::uint64_t scriptedClasses[2] = {kIdScriptedTriggerClauseVtable,
                                              kIdScriptedEffectClauseVtable};
    for (const std::uint64_t id : scriptedClasses) {
        const std::uintptr_t address = LookupQuiet(id);
        if (address != 0) g_targetVtables.push_back(reinterpret_cast<void*>(address));
    }
    std::sort(g_targetVtables.begin(), g_targetVtables.end());
    g_targetVtables.erase(std::unique(g_targetVtables.begin(), g_targetVtables.end()),
                           g_targetVtables.end());
    return true;
}

std::size_t OverrideMark() { return override_detail::g_overrides.size(); }

void OverrideRollback(std::size_t mark) {
    using namespace override_detail;
    if (mark >= g_overrides.size()) return;
    g_overrides.resize(mark);
    for (const std::unique_ptr<ClassPatch>& held : g_patches) {
        ClassPatch& patch = *held;
        std::size_t kept = 0;
        for (const int index : patch.overrideIndices) {
            if (index >= 0 && static_cast<std::size_t>(index) < mark)
                patch.overrideIndices[kept++] = index;
        }
        patch.overrideIndices.resize(kept);
    }
}

unsigned char RegisterOverride(const char* kindName, int shape, const char* key, int wrap,
                               void* body, void* state) {
    using namespace override_detail;
    if (key == nullptr || key[0] == '\0') {
        Log(2, "an override was registered without a key - refused");
        return 0;
    }
    if (g_currentMod[0] == '\0') {
        Log(2, "override %s '%s' registered outside a mod's Configure - refused", kindName, key);
        return 0;
    }
    if (body == nullptr) {
        Log(2, "override %s '%s' (mod '%s') has no body - refused", kindName, key, g_currentMod);
        return 0;
    }
    const char* problem = ck2net::KeyTextProblem(key);
    if (problem != nullptr) {
        Log(2, "override %s '%s' (mod '%s') is not a usable script key: '%s' %s", kindName, key,
            g_currentMod, key, problem);
        return 0;
    }

    for (std::size_t index = 0; index < g_overrides.size(); ++index) {
        const OverrideEntry& existing = g_overrides[index];
        if (existing.shape != shape || std::strcmp(existing.key, key) != 0) continue;
        Log(2, "override %s '%s' (mod '%s') refused: the key is already overridden by mod "
               "'%s' - the first registration wins",
            kindName, key, g_currentMod, existing.modId);
        return 0;
    }
    try {
        g_overrides.reserve(g_overrides.size() + 1);
    } catch (...) {
        Log(2, "the override table could not grow past %zu entries - override %s '%s' (mod '%s') "
               "refused",
            g_overrides.size(), kindName, key, g_currentMod);
        return 0;
    }

    void* engineVtable = nullptr;
    unsigned long long classId = 0;
    const char* why = "the class did not resolve";
    if (!ResolveOverrideClass(key, shape, &engineVtable, &classId, &why)) {
        Log(2, "override %s '%s' (mod '%s') refused: %s - nothing patched, the engine's own "
               "clause stays",
            kindName, key, g_currentMod, why);
        return 0;
    }

    int patchIndex = -1;
    for (std::size_t index = 0; index < g_patches.size(); ++index) {
        const ClassPatch& patch = *g_patches[index];
        if (patch.inUse && patch.shape == shape && patch.engineVtable == engineVtable) {
            patchIndex = static_cast<int>(index);
            break;
        }
    }
    if (patchIndex < 0) {
        std::unique_ptr<ClassPatch> created;
        try {
            created = std::make_unique<ClassPatch>();
            created->overrideIndices.reserve(1);
            g_patches.reserve(g_patches.size() + 1);
        } catch (...) {
            Log(2, "the class-patch table could not grow past %zu entries - override %s '%s' "
                   "(mod '%s') refused",
                g_patches.size(), kindName, key, g_currentMod);
            return 0;
        }
        created->shape = shape;
        created->engineVtable = engineVtable;
        const std::size_t slotCount = shape == CK2NET_CLAUSE_TRIGGER ? 17 : 15;
        const bool copied = CopyVtableSlots(engineVtable, slotCount, created->slots);
        const std::size_t callSlot = shape == CK2NET_CLAUSE_TRIGGER ? kSlotEvaluate : kSlotExecute;
        if (!copied || created->slots[callSlot] == nullptr) {
            Log(2, "override %s '%s' (mod '%s') refused: the class vtable 0x%llx has no callable "
                   "slot %zu - nothing patched",
                kindName, key, g_currentMod,
                static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(engineVtable)),
                callSlot);
            return 0;
        }
        created->original = created->slots[callSlot];
        created->slots[callSlot] = shape == CK2NET_CLAUSE_TRIGGER
                                       ? reinterpret_cast<void*>(&TriggerOverrideEvaluateHook)
                                       : reinterpret_cast<void*>(&EffectOverrideExecuteHook);
        created->inUse = true;
        g_patches.push_back(std::move(created));
        patchIndex = static_cast<int>(g_patches.size() - 1);
    } else {
        try {
            g_patches[patchIndex]->overrideIndices.reserve(
                g_patches[patchIndex]->overrideIndices.size() + 1);
        } catch (...) {
            Log(2, "the class-patch override list could not grow past %zu entries - override %s "
                   "'%s' (mod '%s') refused",
                g_patches[patchIndex]->overrideIndices.size(), kindName, key, g_currentMod);
            return 0;
        }
    }

    const std::size_t overrideIndex = g_overrides.size();
    g_overrides.push_back(OverrideEntry{});
    OverrideEntry& entry = g_overrides.back();
    std::snprintf(entry.key, sizeof(entry.key), "%s", key);
    std::snprintf(entry.modId, sizeof(entry.modId), "%s", g_currentMod);
    entry.shape = shape;
    entry.wrap = wrap != 0 ? 1 : 0;
    entry.body = body;
    entry.state = state;
    entry.patch = patchIndex;
    ClassPatch& patch = *g_patches[patchIndex];
    patch.overrideIndices.push_back(static_cast<int>(overrideIndex));

    const int switched =
        SwitchSeenClauses(shape, engineVtable, static_cast<void*>(&patch.slots[0]));

    Log(0, "override registered: %s '%s' (mod '%s', %s) class vtable 0x%llx (CK2AL id %llu), "
           "%d existing clause(s) switched",
        kindName, key, entry.modId, entry.wrap != 0 ? "wrap" : "replace",
        static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(engineVtable)), classId,
        switched);
    return 1;
}

unsigned char __cdecl TableCallOriginalTrigger() {
    using namespace override_detail;
    if (g_originalDepth <= 0 || g_originalFrame.trigger == nullptr) return 0;
    unsigned char answer = 0;
    __try {
        answer = g_originalFrame.trigger(g_originalFrame.self, g_originalFrame.context);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        answer = 0;
        if (!g_originalFailureWarned) {
            g_originalFailureWarned = true;
            Log(2, "override: calling the engine's original trigger slot faulted - answering "
                   "false and keeping the process running");
        }
    }
    return answer;
}

void __cdecl TableCallOriginalEffect() {
    using namespace override_detail;
    if (g_originalDepth <= 0 || g_originalFrame.effect == nullptr) return;
    __try {
        g_originalFrame.effect(g_originalFrame.self, g_originalFrame.context);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!g_originalFailureWarned) {
            g_originalFailureWarned = true;
            Log(2, "override: calling the engine's original effect slot faulted - contained, "
                   "the process keeps running");
        }
    }
}

// The creator's trampoline answer: only an unknown word's raw-text owner has id 0x34c8, so the swap touches no other clause.
void* __cdecl AdoptUnknownTrigger(void*, void* clause, void* context) {
    if (clause == nullptr) return clause;
    if (g_textClauseWired) {
        __try {
            const auto id = *reinterpret_cast<const std::int32_t*>(
                static_cast<unsigned char*>(clause) + 0x28);
            if (id == ck2net::kUnknownTriggerClauseId) {
                *reinterpret_cast<void**>(clause) = static_cast<void*>(&g_triggerTextVtable[0]);
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    override_detail::AdoptEngineClause(clause, context, CK2NET_CLAUSE_TRIGGER);
    return clause;
}

// The effect factory appends exactly one child per statement; the unknown-key arm's is
// the only one stamped 0x363f. Adopt that last child.
void __cdecl AdoptUnknownEffect(void*, void* block, void* context) {
    if (block == nullptr) return;
    void* child = nullptr;
    __try {
        auto* bytes = static_cast<unsigned char*>(block);
        auto** begin = *reinterpret_cast<void***>(bytes + 0x10);
        auto** end = *reinterpret_cast<void***>(bytes + 0x18);
        if (begin == nullptr || end <= begin) return;
        if (static_cast<std::size_t>(end - begin) > 100000) return;
        child = end[-1];
        if (child == nullptr) return;
        if (g_textClauseWired) {
            const auto id = *reinterpret_cast<const std::int32_t*>(
                static_cast<unsigned char*>(child) + 0x28);
            if (id == ck2net::kUnknownEffectClauseId) {
                *reinterpret_cast<void**>(child) = static_cast<void*>(&g_effectTextVtable[0]);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        child = nullptr;
    }
    if (child != nullptr)
        override_detail::AdoptEngineClause(child, context, CK2NET_CLAUSE_EFFECT);
}

bool BuildTextClauseEngine() {
    g_textClauseWired = false;
    std::uintptr_t triggerVtable = 0;
    std::uintptr_t effectVtable = 0;
    if (!ResolveId(kIdTier2TriggerVtable, "the unknown-trigger text vtable", triggerVtable) ||
        !ResolveId(kIdTier2EffectVtable, "the unknown-effect text vtable", effectVtable)) {
        Log(1, "unknown-word clauses cannot resolve by name: a raw-text owner vtable did "
               "not resolve, so a key registered after the parse stays inert");
        return false;
    }

    auto* trigger = reinterpret_cast<void**>(triggerVtable);
    auto* effect = reinterpret_cast<void**>(effectVtable);
    g_engineTriggerTextVtable = static_cast<void*>(trigger);
    g_engineEffectTextVtable = static_cast<void*>(effect);
    for (std::size_t slot = 0; slot < 17; ++slot) g_triggerTextVtable[slot] = trigger[slot];
    for (std::size_t slot = 0; slot < 15; ++slot) g_effectTextVtable[slot] = effect[slot];

    g_originalTextTrigger =
        reinterpret_cast<unsigned char (*)(void*, void*)>(trigger[6]);
    g_originalTextEffect = reinterpret_cast<void (*)(void*, void*)>(effect[12]);
    if (g_originalTextTrigger == nullptr || g_originalTextEffect == nullptr) {
        Log(1, "unknown-word clauses cannot resolve by name: a raw-text owner's own slot is "
               "null");
        return false;
    }

    g_triggerTextVtable[6] = reinterpret_cast<void*>(&ck2net::TextClauseEvaluateHook);
    g_effectTextVtable[12] = reinterpret_cast<void*>(&ck2net::TextClauseExecuteHook);

    ck2net::TextClauseCallbacks callbacks;
    callbacks.keys = &g_keys;
    callbacks.user = nullptr;
    callbacks.invokeTrigger = &InvokeTextTrigger;
    callbacks.invokeEffect = &InvokeTextEffect;
    callbacks.originalTrigger = g_originalTextTrigger;
    callbacks.originalEffect = g_originalTextEffect;
    callbacks.log = &ClauseLog;
    ck2net::SetTextClauseCallbacks(callbacks);

    g_textClauseWired = true;
    Log(0, "unknown-word clauses resolve by name at evaluation: trigger vtable 0x%llx slot 6, "
           "effect vtable 0x%llx slot 12",
        static_cast<unsigned long long>(triggerVtable),
        static_cast<unsigned long long>(effectVtable));
    return true;
}

}  // namespace ck2net_internal
