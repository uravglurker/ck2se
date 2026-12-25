// Ck2NetClause: see ck2net_clause.h. Layout: [ Head ][ engine base, ^self ][ modId ][ key ];
// the engine destroys only through slot 0, so the free stays in this module.

#include "ck2net_clause.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>

#if defined(_ITERATOR_DEBUG_LEVEL) && (_ITERATOR_DEBUG_LEVEL != 0)
#error "describe constructs an MSVC std::string in engine storage: build release, _ITERATOR_DEBUG_LEVEL 0"
#endif

namespace
{
    constexpr size_t kTriggerBaseSize = 0xB8; // 0x140AB4F10 frees 0xB8
    constexpr size_t kEffectBaseSize = 0x60;  // 0x140544AB0 frees 0x60
    constexpr size_t kTriggerValue = 0x60;    // the value object 0x1406DB210 destroys

    constexpr size_t kTokenTextOffset = 4;
    constexpr size_t kTokenTextMax = 512;

    constexpr size_t kContextRoot = 0xb0;
    constexpr size_t kContextFrom = 0xb8;
    constexpr size_t kContextPrev = 0xc0;
    constexpr size_t kContextCharacter = 0x48;

    constexpr int32_t kTokenEquals = 1;
    constexpr int32_t kTokenLeftBrace = 3;
    constexpr int32_t kTokenRightBrace = 4;
    constexpr int32_t kTokenEnd = 0x13;
    constexpr int32_t kTokenNumber = 0xC;
    constexpr int32_t kTokenYes = 10137;
    constexpr int32_t kTokenNo = 10138;

    constexpr size_t kTriggerSlots = 17;
    constexpr size_t kEffectSlots = 15;

    constexpr size_t kSlotDestroy = 0;          // +0x00
    constexpr size_t kSlotEvaluate = 6;         // +0x30, the trigger's Evaluate
    constexpr size_t kSlotEffectDescribe = 8;   // +0x40, the effect's Describe
    constexpr size_t kSlotTriggerDescribe = 12; // +0x60, the trigger's Describe
    constexpr size_t kSlotEffectExecute = 12;   // +0x60, the effect's Execute

    static_assert(sizeof(std::string) == 0x20,
                  "describe writes into the engine's std::string: the layout is 16 + size + capacity");

    constexpr uint32_t kValueUsable = 1u;   // the token can be what the registration declared
    constexpr uint32_t kValueReported = 2u; // a mismatch has already been logged
    constexpr uint32_t kValueInverted = 4u; // the body's answer is negated ('= no', no value)

    constexpr uint32_t kLive = 0x4343324Eu; // 'N2CC': the object is ours and alive
    constexpr uint32_t kDead = 0x44414544u; // 'DEAD': destroyed, must never be called

    struct Head
    {
        uint32_t magic;
        uint32_t shape;
        uint32_t baseSize;         // 0xB8 or 0x60
        uint32_t allocationSize;   // head + base + strings, for a reader of a dump

        uint32_t valueKind;      // CK2NET_VALUE_*
        uint32_t valueTokenKind; // the token id the script wrote (a number, yes/no, or a word)
        uint32_t valueFlags;     // kValueUsable | kValueReported | kValueInverted, plus

        uint32_t valueScopeKind;

        uint64_t sequence;         // creation order, one per clause, for a dump
        void* body;
        void* state;
        void (*releaseState)(void* state);
        void* value;               // the body's second argument, as coerced
        const Ck2NetClauseEngine* engine;
        char* modId;
        char* key;
    };

    constexpr size_t kBaseOffset = sizeof(Head);
    static_assert(kBaseOffset == 96, "the head is 96 bytes so self - 96 is the head");
    static_assert(kBaseOffset % 16 == 0, "the engine base region must start 16-aligned");

    static_assert(sizeof(Ck2NetClauseInit) == 88, "Init has two ints and ten pointers");
    static_assert(sizeof(Ck2NetClauseApi) == 112, "Api has one int and thirteen pointers");
    static_assert(sizeof(Ck2NetClauseEngine) == 88, "Engine has one int and ten pointers");

    struct Attribution
    {
        const char* modId;
        const char* key;
        void* scope;
        void* context;
    };

    static_assert(sizeof(Attribution) == sizeof(Ck2NetClauseAttribution),
                  "the public attribution view is this record");

    std::atomic<int> g_live(0);
    std::atomic<int> g_allocations(0);
    std::atomic<int> g_frees(0);
    std::atomic<int> g_baseDestructions(0);
    std::atomic<int> g_useAfterDestroy(0);
    std::atomic<uint64_t> g_sequence(0);

    const Ck2NetClauseEngine* g_engine = nullptr;
    bool g_closed = false;
    void* g_triggerVtable[kTriggerSlots];
    void* g_effectVtable[kEffectSlots];

    constexpr size_t kAttributionStackMax = 16;

    thread_local Attribution g_attribution = {nullptr, nullptr, nullptr, nullptr};
    thread_local Attribution g_attributionStack[kAttributionStackMax] = {};
    thread_local size_t g_attributionDepth = 0;

    void Log(const Ck2NetClauseEngine* engine, int level, const char* text)
    {
        if (engine != nullptr && engine->log != nullptr && text != nullptr)
            engine->log(level, text);
    }

    Head* HeadOf(void* self)
    {
        return reinterpret_cast<Head*>(static_cast<unsigned char*>(self) - sizeof(Head));
    }

    bool CallEffectBody(void* body, void* scope, void* value, void* state, unsigned long& code)
    {
        code = 0;
        __try
        {
            reinterpret_cast<void(__cdecl*)(void*, void*, void*)>(body)(scope, value, state);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            code = GetExceptionCode();
            return false;
        }
    }

    bool Validate(Head* head, uint32_t shape)
    {
        if (head->magic != kLive || head->shape != shape)
        {
            g_useAfterDestroy.fetch_add(1, std::memory_order_relaxed);
            return false;
        }
        return head->body != nullptr && head->engine != nullptr && head->modId != nullptr && head->key != nullptr;
    }

    struct Coerced
    {
        bool ok = false;
        void* value = nullptr;
        int32_t tokenKind = 0;      // 0 when the statement wrote no value at all
        const char* text = nullptr; // the record's text; only a string is copied
    };

    size_t TextLength(const char* text)
    {
        size_t length = 0;
        while (length + 1 < kTokenTextMax && text[length] != '\0')
            ++length;
        return length;
    }

    Coerced CoerceToken(int valueKind, const void* token)
    {
        Coerced out;
        if (token == nullptr)
            return out;

        std::memcpy(&out.tokenKind, token, sizeof(out.tokenKind));
        out.text = static_cast<const char*>(token) + kTokenTextOffset;

        switch (valueKind)
        {
        case CK2NET_VALUE_INT:
            if (out.tokenKind != kTokenNumber)
                return out;
            out.ok = true;
            out.value = reinterpret_cast<void*>(static_cast<std::intptr_t>(std::atoi(out.text)));
            return out;
        case CK2NET_VALUE_BOOL:
            if (out.tokenKind == kTokenYes)
            {
                out.ok = true;
                out.value = reinterpret_cast<void*>(static_cast<std::intptr_t>(1));
            }
            else if (out.tokenKind == kTokenNo)
            {
                out.ok = true; // false is a null value, which the thunk reads as 0
            }
            return out;
        case CK2NET_VALUE_STRING:
            if (out.tokenKind == kTokenEquals || out.tokenKind == kTokenLeftBrace ||
                out.tokenKind == kTokenRightBrace || out.tokenKind == kTokenEnd)
                return out;
            out.ok = true;
            out.value = const_cast<char*>(out.text); // replaced by the copy in the clause
            return out;
        case CK2NET_VALUE_SCOPE:
            if (out.tokenKind == kTokenEquals || out.tokenKind == kTokenLeftBrace ||
                out.tokenKind == kTokenRightBrace || out.tokenKind == kTokenEnd ||
                out.tokenKind == kTokenNumber || out.tokenKind == kTokenYes ||
                out.tokenKind == kTokenNo)
                return out;
            out.ok = true;
            out.value = const_cast<char*>(out.text); // replaced by the copy in the clause
            return out;
        default:
            return out;
        }
    }

    void ReportValueMismatch(Head* head)
    {
        if ((head->valueFlags & kValueReported) != 0)
            return;
        head->valueFlags |= kValueReported;

        const char* wrote = "another token kind";
        switch (head->valueTokenKind)
        {
        case 0: wrote = "no '= <value>'"; break;
        case kTokenNumber: wrote = "a number"; break;
        case kTokenYes: wrote = "yes"; break;
        case kTokenNo: wrote = "no"; break;
        case kTokenEquals: wrote = "'='"; break;
        case kTokenLeftBrace: wrote = "a block"; break;
        case kTokenRightBrace: wrote = "the end of the block"; break;
        case kTokenEnd: wrote = "the end of the file"; break;
        default: break;
        }

        char line[320];
        std::snprintf(line, sizeof(line),
                      "ck2net: %s mod=%s key=%s declares value kind %u and the script wrote %s"
                      " - not delivered, %s",
                      head->shape == CK2NET_CLAUSE_TRIGGER ? "trigger" : "effect", head->modId,
                      head->key, head->valueKind, wrote,
                      head->shape == CK2NET_CLAUSE_TRIGGER ? "answering false" : "skipped");
        Log(head->engine, CK2NET_CLAUSE_LOG_ERROR, line);
    }

    void* ScopeValueForCall(Head* head, void* scope)
    {
        if (head->engine->resolveScopeValue == nullptr)
            return nullptr;
        void* object = nullptr;
        int kind = 0;
        const int answer = head->engine->resolveScopeValue(
            scope, static_cast<int>(head->valueTokenKind),
            static_cast<const char*>(head->value),
            static_cast<int>(head->valueScopeKind), &object, &kind, &head->valueFlags);
        return answer == 1 && object != nullptr ? object : nullptr;
    }

    template <uint32_t Shape>
    unsigned char __cdecl SlotEvaluate(void* self, void* context)
    {
        Head* head = HeadOf(self);
        if (!Validate(head, Shape))
            return 0;
        if ((head->valueFlags & kValueUsable) == 0)
        {
            ReportValueMismatch(head);
            return 0;
        }

        void* scope = head->engine->resolveScope != nullptr ? head->engine->resolveScope(context) : nullptr;

        const Attribution previous = g_attribution;
        g_attribution = {head->modId, head->key, scope, context};

        void* value = head->value;
        if (head->valueKind == CK2NET_VALUE_SCOPE)
        {
            value = ScopeValueForCall(head, scope);
            if (value == nullptr)
            {
                g_attribution = previous;
                return 0;
            }
        }

        auto body = reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(head->body);
        const unsigned char result = body(scope, value, head->state);

        g_attribution = previous;
        return (head->valueFlags & kValueInverted) != 0 ? static_cast<unsigned char>(result == 0)
                                                        : result;
    }

    bool HasChildren(void* self)
    {
        auto* bytes = static_cast<unsigned char*>(self);
        auto* begin = *reinterpret_cast<void***>(bytes + 0x10);
        auto* end = *reinterpret_cast<void***>(bytes + 0x18);
        return begin != nullptr && end > begin;
    }

    template <uint32_t Shape>
    void __cdecl SlotExecute(void* self, void* context)
    {
        Head* head = HeadOf(self);
        if (!Validate(head, Shape))
            return;
        if ((head->valueFlags & kValueUsable) == 0)
        {
            ReportValueMismatch(head);
            return;
        }

        void* scope = head->engine->resolveScope != nullptr ? head->engine->resolveScope(context) : nullptr;

        const Attribution previous = g_attribution;
        g_attribution = {head->modId, head->key, scope, context};

        void* value = head->value;
        if (head->valueKind == CK2NET_VALUE_SCOPE)
        {
            value = ScopeValueForCall(head, scope);
            if (value == nullptr)
            {
                g_attribution = previous;
                return;
            }
        }

        unsigned long fault = 0;
        const bool ran = CallEffectBody(head->body, scope, value, head->state, fault);
        if (!ran)
        {
            char line[256];
            std::snprintf(line, sizeof(line),
                          "ck2net: effect body failed: mod=%s key=%s (exception 0x%08lx) - contained, the process keeps running",
                          head->modId != nullptr ? head->modId : "?",
                          head->key != nullptr ? head->key : "?", fault);
            Log(head->engine, CK2NET_CLAUSE_LOG_ERROR, line);
        }
        else if (head->engine->effectVtable != nullptr && HasChildren(self))
        {
            auto walk = reinterpret_cast<void(__cdecl*)(void*, void*)>(head->engine->effectVtable[kSlotEffectExecute]);
            if (walk != nullptr)
                walk(self, context);
        }

        g_attribution = previous;
    }

    // A managed clause has no script text behind it, so it describes no line of its own. A
    // trigger that needs a condition line is wrapped in the engine's trigger custom_tooltip
    // class instead (SetDecisionConditionTooltip), the way an effect is wrapped for EffectTooltip.
    template <uint32_t Shape>
    void* __cdecl SlotDescribe(void* self, void* text, void* context)
    {
        (void)self;
        (void)context;
        (void)Shape;
        if (text == nullptr)
            return text;

        ::new (text) std::string("");
        return text;
    }

    template <uint32_t Shape>
    void* __cdecl SlotDestroyOf(void* self, int flags)
    {
        Head* head = HeadOf(self);
        if (head->magic != kLive || head->shape != Shape)
        {
            g_useAfterDestroy.fetch_add(1, std::memory_order_relaxed);
            Log(g_engine, CK2NET_CLAUSE_LOG_WARNING, "ck2net: clause destroyed twice, second destroy ignored");
            return self;
        }

        const Ck2NetClauseEngine* engine = head->engine;
        head->magic = kDead;

        if (head->releaseState != nullptr && head->state != nullptr)
            head->releaseState(head->state);
        head->state = nullptr;
        head->body = nullptr;

        if (engine != nullptr)
        {
            if constexpr (Shape == CK2NET_CLAUSE_TRIGGER)
            {
                if (engine->dtorValue != nullptr)
                    engine->dtorValue(static_cast<unsigned char*>(self) + kTriggerValue);
                if (engine->dtorTriggerBase != nullptr)
                    engine->dtorTriggerBase(self);
            }
            else if (engine->dtorEffectBase != nullptr)
            {
                engine->dtorEffectBase(self);
            }
            g_baseDestructions.fetch_add(1, std::memory_order_relaxed);
        }

        g_live.fetch_sub(1, std::memory_order_relaxed);

        if ((flags & 1) != 0)
        {
            g_frees.fetch_add(1, std::memory_order_relaxed);
            ::operator delete(head);
        }
        return self;
    }

    size_t BaseSizeOf(uint32_t shape)
    {
        if (shape == CK2NET_CLAUSE_TRIGGER)
            return kTriggerBaseSize;
        if (shape == CK2NET_CLAUSE_EFFECT)
            return kEffectBaseSize;
        return 0;
    }

    void* ReadContextPointer(void* base, size_t offset)
    {
        if (base == nullptr)
            return nullptr;
        __try
        {
            return *reinterpret_cast<void**>(static_cast<unsigned char*>(base) + offset);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }
}

void Ck2NetClause_FillApi(Ck2NetClauseApi* api)
{
    if (api == nullptr)
        return;

    api->version = CK2NET_CLAUSE_API_VERSION;
    api->engine = g_engine;
    api->create = &Ck2NetClause_Create;
    api->destroy = &Ck2NetClause_Destroy;
    api->evaluate = &Ck2NetClause_Evaluate;
    api->execute = &Ck2NetClause_Execute;
    api->release = &Ck2NetClause_Release;
    api->shutdown = &Ck2NetClause_Shutdown;
    api->current = &Ck2NetClause_Current;
    api->liveCount = []() { return g_live.load(std::memory_order_relaxed); };
    api->allocationCount = []() { return g_allocations.load(std::memory_order_relaxed); };
    api->freeCount = []() { return g_frees.load(std::memory_order_relaxed); };
    api->baseDestructionCount = []() { return g_baseDestructions.load(std::memory_order_relaxed); };
    api->useAfterDestroyCount = []() { return g_useAfterDestroy.load(std::memory_order_relaxed); };
}

int Ck2NetClause_Initialize(const Ck2NetClauseEngine* engine)
{
    if (engine == nullptr || engine->version != CK2NET_CLAUSE_API_VERSION ||
        engine->triggerVtable == nullptr || engine->effectVtable == nullptr ||
        engine->ctorTrigger == nullptr || engine->ctorEffect == nullptr ||
        engine->dtorTriggerBase == nullptr || engine->dtorEffectBase == nullptr)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: clause engine incomplete, no clause will be built");
        return CK2NET_CLAUSE_REFUSED;
    }
    if (g_engine != nullptr && g_engine != engine)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: a second clause engine was offered, refused");
        return CK2NET_CLAUSE_REFUSED;
    }

    for (size_t slot = 0; slot < kTriggerSlots; ++slot)
        g_triggerVtable[slot] = engine->triggerVtable[slot];
    for (size_t slot = 0; slot < kEffectSlots; ++slot)
        g_effectVtable[slot] = engine->effectVtable[slot];

    g_triggerVtable[kSlotDestroy] = reinterpret_cast<void*>(&SlotDestroyOf<CK2NET_CLAUSE_TRIGGER>);
    g_triggerVtable[kSlotEvaluate] = reinterpret_cast<void*>(&SlotEvaluate<CK2NET_CLAUSE_TRIGGER>);
    g_triggerVtable[kSlotTriggerDescribe] = reinterpret_cast<void*>(&SlotDescribe<CK2NET_CLAUSE_TRIGGER>);

    g_effectVtable[kSlotDestroy] = reinterpret_cast<void*>(&SlotDestroyOf<CK2NET_CLAUSE_EFFECT>);
    g_effectVtable[kSlotEffectDescribe] = reinterpret_cast<void*>(&SlotDescribe<CK2NET_CLAUSE_EFFECT>);
    g_effectVtable[kSlotEffectExecute] = reinterpret_cast<void*>(&SlotExecute<CK2NET_CLAUSE_EFFECT>);

    if (g_triggerVtable[kSlotEffectDescribe] != engine->triggerVtable[kSlotEffectDescribe] ||
        g_triggerVtable[kSlotDestroy] == engine->triggerVtable[kSlotDestroy] ||
        g_triggerVtable[kSlotEvaluate] == engine->triggerVtable[kSlotEvaluate] ||
        g_triggerVtable[kSlotTriggerDescribe] == engine->triggerVtable[kSlotTriggerDescribe] ||
        g_effectVtable[kSlotDestroy] == engine->effectVtable[kSlotDestroy] ||
        g_effectVtable[kSlotEffectDescribe] == engine->effectVtable[kSlotEffectDescribe] ||
        g_effectVtable[kSlotEffectExecute] == engine->effectVtable[kSlotEffectExecute])
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: the patched clause vtables are wrong, refused");
        return CK2NET_CLAUSE_REFUSED;
    }

    g_engine = engine;
    return CK2NET_CLAUSE_BOUND;
}

void* Ck2NetClause_Create(const Ck2NetClauseInit* init, const Ck2NetClauseEngine* engine)
{
    if (init == nullptr || engine == nullptr)
        return nullptr;
    if (g_engine == nullptr || g_engine != engine)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: clause engine was not initialized, clause refused");
        return nullptr;
    }
    if (g_closed)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: the clause module is shut down, clause refused");
        return nullptr;
    }

    const size_t baseSize = BaseSizeOf(static_cast<uint32_t>(init->shape));
    if (baseSize == 0)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: unknown clause shape, clause refused");
        return nullptr;
    }
    if (init->body == nullptr || init->modId == nullptr || init->key == nullptr || init->key[0] == '\0')
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: clause without a body or a key, clause refused");
        return nullptr;
    }
    if (init->state != nullptr && init->releaseState == nullptr)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: clause state has no release, clause refused rather than leaked");
        return nullptr;
    }
    if (init->shape == CK2NET_CLAUSE_TRIGGER && engine->dtorValue == nullptr)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR,
            "ck2net: a trigger clause needs the value destructor, clause refused");
        return nullptr;
    }

    const bool declaresValue = init->valueKind != CK2NET_VALUE_NONE;
    if (declaresValue && init->valueKind != CK2NET_VALUE_INT &&
        init->valueKind != CK2NET_VALUE_BOOL && init->valueKind != CK2NET_VALUE_STRING &&
        init->valueKind != CK2NET_VALUE_SCOPE)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR,
            "ck2net: a clause asks for a value kind this module does not deliver, clause refused");
        return nullptr;
    }
    if (init->valueKind == CK2NET_VALUE_SCOPE && engine->resolveScopeValue == nullptr)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR,
            "ck2net: a clause asks for a scope value and this host has no scope resolver, clause refused");
        return nullptr;
    }
    const Coerced coerced = CoerceToken(init->valueKind, init->valueToken);
    const bool copiesText =
        declaresValue && coerced.ok &&
        (init->valueKind == CK2NET_VALUE_STRING || init->valueKind == CK2NET_VALUE_SCOPE);
    const size_t valueTextLength = copiesText ? TextLength(coerced.text) : 0;

    bool inverted = false;
    if (!declaresValue && init->shape == CK2NET_CLAUSE_TRIGGER && init->valueToken != nullptr)
    {
        int32_t tokenKind = 0;
        std::memcpy(&tokenKind, init->valueToken, sizeof(tokenKind));
        inverted = tokenKind == kTokenNo;
    }

    const size_t modIdLength = std::strlen(init->modId);
    const size_t keyLength = std::strlen(init->key);
    const size_t total = sizeof(Head) + baseSize + modIdLength + 1 + keyLength + 1 +
                         (copiesText ? valueTextLength + 1 : 0);

    void* memory = ::operator new(total, std::nothrow);
    if (memory == nullptr)
    {
        Log(engine, CK2NET_CLAUSE_LOG_ERROR, "ck2net: out of memory for a clause, clause refused");
        return nullptr;
    }

    unsigned char* block = static_cast<unsigned char*>(memory);
    Head* head = reinterpret_cast<Head*>(block);
    void* self = block + sizeof(Head);

    if (init->shape == CK2NET_CLAUSE_TRIGGER)
        engine->ctorTrigger(self, init->ctorArgs[0], init->ctorArgs[1], init->ctorArgs[2]);
    else
        engine->ctorEffect(self, init->ctorArgs[0], init->ctorArgs[1], init->ctorArgs[2]);

    *static_cast<void**>(self) =
        init->shape == CK2NET_CLAUSE_TRIGGER ? static_cast<void*>(g_triggerVtable)
                                             : static_cast<void*>(g_effectVtable);

    char* modId = static_cast<char*>(self) + baseSize;
    char* key = modId + modIdLength + 1;
    std::memcpy(modId, init->modId, modIdLength + 1);
    std::memcpy(key, init->key, keyLength + 1);

    char* valueText = key + keyLength + 1;
    if (copiesText)
        std::memcpy(valueText, coerced.text, valueTextLength + 1);

    head->magic = kLive;
    head->shape = static_cast<uint32_t>(init->shape);
    head->baseSize = static_cast<uint32_t>(baseSize);
    head->allocationSize = static_cast<uint32_t>(total);
    head->sequence = g_sequence.fetch_add(1, std::memory_order_relaxed);
    head->body = init->body;
    head->state = init->state;
    head->releaseState = init->releaseState;
    head->valueKind = static_cast<uint32_t>(init->valueKind);
    head->valueTokenKind = static_cast<uint32_t>(coerced.tokenKind);
    head->valueScopeKind =
        init->valueKind == CK2NET_VALUE_SCOPE ? CK2NET_SCOPE_KIND_CHARACTER : 0u;
    head->valueFlags = (declaresValue && !coerced.ok) ? 0u : kValueUsable;
    if (inverted)
        head->valueFlags |= kValueInverted;
    head->value = init->value; // a clause with no declared value keeps the old contract
    if (declaresValue && coerced.ok)
        head->value = copiesText ? static_cast<void*>(valueText) : coerced.value;
    head->engine = engine;
    head->modId = modId;
    head->key = key;

    g_allocations.fetch_add(1, std::memory_order_relaxed);
    g_live.fetch_add(1, std::memory_order_relaxed);
    return self;
}

void* Ck2NetClause_Destroy(void* clause, int flags)
{
    if (clause == nullptr)
        return nullptr;

    Head* head = HeadOf(clause);
    if (head->magic != kLive)
    {
        g_useAfterDestroy.fetch_add(1, std::memory_order_relaxed);
        Log(g_engine, CK2NET_CLAUSE_LOG_WARNING, "ck2net: clause destroyed twice, second destroy ignored");
        return clause;
    }

    void** vtable = *static_cast<void***>(clause);
    auto slot = reinterpret_cast<void*(__cdecl*)(void*, int)>(vtable[kSlotDestroy]);
    return slot(clause, flags);
}

unsigned char Ck2NetClause_Evaluate(void* clause, void* context)
{
    if (clause == nullptr)
        return 0;

    Head* head = HeadOf(clause);
    if (head->magic != kLive)
    {
        g_useAfterDestroy.fetch_add(1, std::memory_order_relaxed);
        Log(g_engine, CK2NET_CLAUSE_LOG_WARNING, "ck2net: evaluate on a destroyed or foreign clause");
        return 0;
    }

    void** vtable = *static_cast<void***>(clause);
    auto slot = reinterpret_cast<unsigned char(__cdecl*)(void*, void*)>(vtable[kSlotEvaluate]);
    return slot(clause, context);
}

void Ck2NetClause_Execute(void* clause, void* context)
{
    if (clause == nullptr)
        return;

    Head* head = HeadOf(clause);
    if (head->magic != kLive)
    {
        g_useAfterDestroy.fetch_add(1, std::memory_order_relaxed);
        Log(g_engine, CK2NET_CLAUSE_LOG_WARNING, "ck2net: execute on a destroyed or foreign clause");
        return;
    }

    void** vtable = *static_cast<void***>(clause);
    auto slot = reinterpret_cast<void(__cdecl*)(void*, void*)>(vtable[kSlotEffectExecute]);
    slot(clause, context);
}

int Ck2NetClause_InvokeText(int shape, void* body, void* state, const char* modId,
                            const char* key, int valueKind, int valueForm,
                            const char* valueText, size_t valueTextLength, int saysNo,
                            Ck2NetClauseResolveWordFn resolveWord, void* resolveUser,
                            void* clause, void* scope, void* context,
                            unsigned char* result)
{
    if (result != nullptr)
        *result = 0;
    if (body == nullptr || modId == nullptr || key == nullptr)
        return 0;
    if (shape != CK2NET_CLAUSE_TRIGGER && shape != CK2NET_CLAUSE_EFFECT)
        return 0;
    if (valueForm == CK2NET_TEXT_NONE)
        return 0; // the caller runs the engine's own slot

    char valueBuffer[kTokenTextMax];
    valueBuffer[0] = '\0';
    const bool hasValueText = valueText != nullptr && valueTextLength != 0 &&
                              valueTextLength < sizeof(valueBuffer);
    if (hasValueText)
    {
        std::memcpy(valueBuffer, valueText, valueTextLength);
        valueBuffer[valueTextLength] = '\0';
    }

    const Attribution previous = g_attribution;
    g_attribution = {modId, key, scope, context};

    void* value = nullptr;
    bool usable = true;
    bool handledWithoutBody = false;
    bool invert = false;
    switch (valueKind)
    {
    case CK2NET_VALUE_NONE:
        invert = shape == CK2NET_CLAUSE_TRIGGER && valueForm == CK2NET_TEXT_BOOL && saysNo != 0;
        break;
    case CK2NET_VALUE_INT:
        if (valueForm != CK2NET_TEXT_NUMBER || !hasValueText)
            usable = false;
        else
            value = reinterpret_cast<void*>(static_cast<std::intptr_t>(std::atoi(valueBuffer)));
        break;
    case CK2NET_VALUE_BOOL:
        if (valueForm != CK2NET_TEXT_BOOL)
            usable = false;
        else
            value = reinterpret_cast<void*>(static_cast<std::intptr_t>(saysNo != 0 ? 0 : 1));
        break;
    case CK2NET_VALUE_STRING:
        if (valueForm == CK2NET_TEXT_MISSING || valueForm == CK2NET_TEXT_BLOCK ||
            !hasValueText)
            usable = false;
        else
            value = valueBuffer;
        break;
    case CK2NET_VALUE_SCOPE:
        if (valueForm != CK2NET_TEXT_WORD || !hasValueText || resolveWord == nullptr)
        {
            usable = false;
        }
        else
        {
            void* object = nullptr;
            const int answer =
                resolveWord(resolveUser, clause, scope, valueBuffer, &object, nullptr);
            if (answer == 1 && object != nullptr)
                value = object;
            else
                handledWithoutBody = true; // the resolver wrote its own line
        }
        break;
    default:
        usable = false;
        break;
    }

    if (!usable)
    {
        g_attribution = previous;
        return 2;
    }
    if (handledWithoutBody)
    {
        g_attribution = previous;
        return 3;
    }

    if (shape == CK2NET_CLAUSE_TRIGGER)
    {
        auto fn = reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(body);
        const unsigned char answer = fn(scope, value, state);
        if (result != nullptr)
            *result = invert ? static_cast<unsigned char>(answer == 0) : answer;
    }
    else
    {
        unsigned long fault = 0;
        const bool completed = CallEffectBody(body, scope, value, state, fault);
        if (!completed)
        {
            char line[256];
            std::snprintf(line, sizeof(line),
                          "ck2net: effect body failed: mod=%s key=%s (exception 0x%08lx) - "
                          "contained, the process keeps running",
                          modId, key, fault);
            Log(g_engine, CK2NET_CLAUSE_LOG_ERROR, line);
        }
    }

    g_attribution = previous;
    return 1;
}

int Ck2NetClause_InvokeOverride(int shape, void* body, void* state, const char* modId,
                                const char* key, void* context, unsigned char* result)
{
    if (result != nullptr)
        *result = 0;
    if (body == nullptr || modId == nullptr || key == nullptr)
        return 0;
    if (shape != CK2NET_CLAUSE_TRIGGER && shape != CK2NET_CLAUSE_EFFECT)
        return 0;

    void* scope =
        g_engine != nullptr && g_engine->resolveScope != nullptr ? g_engine->resolveScope(context) : nullptr;

    const Attribution previous = g_attribution;
    g_attribution = {modId, key, scope, context};

    if (shape == CK2NET_CLAUSE_TRIGGER)
    {
        auto fn = reinterpret_cast<unsigned char(__cdecl*)(void*, void*, void*)>(body);
        const unsigned char answer = fn(scope, nullptr, state);
        if (result != nullptr)
            *result = answer;
    }
    else
    {
        unsigned long fault = 0;
        if (!CallEffectBody(body, scope, nullptr, state, fault))
        {
            char line[256];
            std::snprintf(line, sizeof(line),
                          "ck2net: effect body failed: mod=%s key=%s (exception 0x%08lx) - "
                          "contained, the process keeps running",
                          modId, key, fault);
            Log(g_engine, CK2NET_CLAUSE_LOG_ERROR, line);
        }
    }

    g_attribution = previous;
    return 1;
}

int Ck2NetClause_Release(void* clause)
{
    if (clause == nullptr)
        return 1;

    Head* head = HeadOf(clause);
    if (head->magic != kDead)
    {
        Log(g_engine, CK2NET_CLAUSE_LOG_WARNING, "ck2net: release on a clause that was not destroyed first");
        return 1;
    }

    ::operator delete(head);
    g_frees.fetch_add(1, std::memory_order_relaxed);
    return 0;
}

int Ck2NetClause_Shutdown(void)
{
    const int live = g_live.load(std::memory_order_relaxed);
    if (live != 0)
    {
        Log(g_engine, CK2NET_CLAUSE_LOG_ERROR,
            "ck2net: shutdown refused, a clause is still live");
        return CK2NET_CLAUSE_REFUSED;
    }

    g_closed = true;
    return CK2NET_CLAUSE_BOUND;
}

const Ck2NetClauseAttribution* Ck2NetClause_Current(void)
{
    return reinterpret_cast<const Ck2NetClauseAttribution*>(&g_attribution);
}

int Ck2NetClause_PushAttribution(const char* modId, const char* key, void* scope, void* context)
{
    if (g_attributionDepth >= kAttributionStackMax)
        return 0;
    g_attributionStack[g_attributionDepth++] = g_attribution;
    g_attribution = {modId, key, scope, context};
    return 1;
}

int Ck2NetClause_PopAttribution(void)
{
    if (g_attributionDepth == 0)
        return 0;
    g_attribution = g_attributionStack[--g_attributionDepth];
    return 1;
}

void* Ck2NetClause_ContextCharacter(void* context, int slot)
{
    if (context == nullptr)
        return nullptr;

    size_t offset = 0;
    bool emptyWhenSelf = false;
    switch (slot)
    {
    case CK2NET_CONTEXT_ROOT:
        offset = kContextRoot;
        break;
    case CK2NET_CONTEXT_FROM:
        offset = kContextFrom;
        emptyWhenSelf = true;
        break;
    case CK2NET_CONTEXT_PREV:
        offset = kContextPrev;
        emptyWhenSelf = true;
        break;
    default:
        return nullptr;
    }

    void* target = ReadContextPointer(context, offset);
    if (target == nullptr || (emptyWhenSelf && target == context))
        return nullptr;
    return ReadContextPointer(target, kContextCharacter);
}
