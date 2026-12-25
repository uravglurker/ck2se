// Ck2NetClause: a script clause the engine owns whose body is a managed delegate.
//
// Trigger 0x1410B89F0 (17 slots) and effect 0x14103E330 (15): we own 0, 6 and 12 of the
// trigger and 0, 8 and 12 of the effect and copy the rest. Slot 8 of a trigger stays the
// engine's bool stub - a describe signature there writes 32 bytes through an unvalidated
// register.
//
// The body's value is NOT the object at +0x60 (that is the key); it is the cached record at
// ctx+0x438, which valueToken carries.

#ifndef CK2NET_CLAUSE_H
#define CK2NET_CLAUSE_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    CK2NET_CLAUSE_TRIGGER = 1, // generic AND clause: vtable 0x1410B89F0, 0xB8 bytes
    CK2NET_CLAUSE_EFFECT = 2,  // effect base: vtable 0x14103E330, 0x60 bytes
};

enum
{
    CK2NET_CLAUSE_BOUND = 0,
    CK2NET_CLAUSE_REFUSED = 1, // a missing function, a version mismatch, a second engine
};

#define CK2NET_CLAUSE_API_VERSION 3

// Init.valueKind (docs/ABI.md): INT the script number; BOOL 1/0, never inverted; STRING
// UTF-8, valid for the call only; SCOPE a word resolved per call; NONE no value, read only so
// '= no' answers the NEGATION of the body. A token of another kind is never coerced.
enum
{
    CK2NET_VALUE_NONE = 0,
    CK2NET_VALUE_INT = 1,
    CK2NET_VALUE_BOOL = 2,
    CK2NET_VALUE_STRING = 3,
    CK2NET_VALUE_SCOPE = 4, // ABI kind 4: resolved through the host's scope-link engine
};

enum
{
    CK2NET_SCOPE_KIND_CHARACTER = 1, // docs/ABI.md entry 17's ScopeKind.Character
};

enum
{
    CK2NET_SCOPE_REPORTED_NOT_KEY = 1u << 3, // no navigation row, or a named family below
    CK2NET_SCOPE_REPORTED_KIND = 1u << 4,    // the row produces another kind
    CK2NET_SCOPE_REPORTED_EMPTY = 1u << 5,   // the link did not resolve (+0xd4 == 0)
};

enum
{
    CK2NET_CLAUSE_LOG_INFO = 0,
    CK2NET_CLAUSE_LOG_WARNING = 1,
    CK2NET_CLAUSE_LOG_ERROR = 2,
};

typedef struct Ck2NetClauseEngine
{
    int version; // CK2NET_CLAUSE_API_VERSION

    void** triggerVtable;
    void** effectVtable;

    void (*ctorTrigger)(void* self, void* argument0, void* argument1, void* argument2);
    void (*ctorEffect)(void* self, void* argument0, void* argument1, void* argument2);

    // 0x1406DB210: required for a trigger - skipping it leaves a registry entry into freed memory.
    void (*dtorValue)(void* value);

    void (*dtorTriggerBase)(void* self);
    void (*dtorEffectBase)(void* self);

    void* (*resolveScope)(void* context);

    void (*log)(int level, const char* text);

    int (*resolveScopeValue)(void* scope, int tokenId, const char* text, int declaredKind,
                             void** outObject, int* outKind, unsigned* reportedFlags);
} Ck2NetClauseEngine;

typedef struct Ck2NetClauseInit
{
    int shape;

    int valueKind;

    void* body;

    void* state;
    void (*releaseState)(void* state);

    void* value;

    const char* modId;
    const char* key;

    void* ctorArgs[3];

    const void* valueToken;
} Ck2NetClauseInit;

enum
{
    CK2NET_CONTEXT_ROOT = 0, // ctx + 0xb0, then that context's character at + 0x48
    CK2NET_CONTEXT_FROM = 1, // ctx + 0xb8, empty when it points at ctx (top of the stack)
    CK2NET_CONTEXT_PREV = 2, // ctx + 0xc0, empty when it points at ctx (top of the stack)
};

typedef struct Ck2NetClauseAttribution
{
    const char* modId;
    const char* key;
    void* scope;

    void* context;
} Ck2NetClauseAttribution;

typedef struct Ck2NetClauseApi
{
    int version; // CK2NET_CLAUSE_API_VERSION

    const Ck2NetClauseEngine* engine;

    void* (*create)(const Ck2NetClauseInit* init, const Ck2NetClauseEngine* engine);

    void* (*destroy)(void* clause, int flags);

    unsigned char (*evaluate)(void* clause, void* context);
    void (*execute)(void* clause, void* context);

    int (*release)(void* clause);

    int (*shutdown)(void);

    const Ck2NetClauseAttribution* (*current)(void);

    int (*liveCount)(void);
    int (*allocationCount)(void);
    int (*freeCount)(void);
    int (*baseDestructionCount)(void); // engine base destructors chained
    int (*useAfterDestroyCount)(void);
} Ck2NetClauseApi;

int Ck2NetClause_Initialize(const Ck2NetClauseEngine* engine);

void* Ck2NetClause_Create(const Ck2NetClauseInit* init, const Ck2NetClauseEngine* engine);
void* Ck2NetClause_Destroy(void* clause, int flags);
int Ck2NetClause_Release(void* clause);
unsigned char Ck2NetClause_Evaluate(void* clause, void* context);
void Ck2NetClause_Execute(void* clause, void* context);
int Ck2NetClause_Shutdown(void);
const Ck2NetClauseAttribution* Ck2NetClause_Current(void);

void* Ck2NetClause_ContextCharacter(void* context, int slot);

// Pushes one call-scoped attribution onto the game thread's stack: the head's modId bytes must
// stay valid until the matching Pop. False at the 16-entry cap, leaving the current one set.
int Ck2NetClause_PushAttribution(const char* modId, const char* key, void* scope, void* context);
int Ck2NetClause_PopAttribution(void);

void Ck2NetClause_FillApi(Ck2NetClauseApi* api);

enum
{
    CK2NET_TEXT_NONE = 0,
    CK2NET_TEXT_MISSING = 1,
    CK2NET_TEXT_BLOCK = 2,
    CK2NET_TEXT_NUMBER = 3,
    CK2NET_TEXT_BOOL = 4,
    CK2NET_TEXT_WORD = 5,
    CK2NET_TEXT_OPERATOR = 6, // a non-'=' operator; a declared value refuses it by name
};

typedef int (*Ck2NetClauseResolveWordFn)(void* user, void* clause, void* scope,
                                         const char* word, void** outObject,
                                         unsigned* reportedFlags);

// Runs a body for a clause the ENGINE built for an unknown word: the captured text is
// coerced here with CoerceToken's rules. 1 ran, 2 value refused, 3 unresolved scope.
int Ck2NetClause_InvokeText(int shape, void* body, void* state, const char* modId,
                            const char* key, int valueKind, int valueForm,
                            const char* valueText, size_t valueTextLength, int saysNo,
                            Ck2NetClauseResolveWordFn resolveWord, void* resolveUser,
                            void* clause, void* scope, void* context,
                            unsigned char* result);

// Runs a body for a clause the ENGINE built for a key a mod overrode: the same attribution,
// effect fault containment and no-allocation-per-evaluation contract as a clause of ours. The
// scope comes from the evaluation context (ctx+0x48); the value is null, because the engine's
// class keeps a value in class-specific fields that its own original slot reads. 1 ran, 0 refused.
int Ck2NetClause_InvokeOverride(int shape, void* body, void* state, const char* modId,
                                const char* key, void* context, unsigned char* result);

#ifdef __cplusplus
}
#endif

#endif // CK2NET_CLAUSE_H
