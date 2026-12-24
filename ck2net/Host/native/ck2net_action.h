// Ck2NetAction: a listener on an engine on_action fire, with the action's scope.
//
// A listener is a detour on COnAction::Fire 0x1408AD280, not a row in the action table: it
// runs every managed body registered under the name, then calls the trampoline, so a parsed
// on_action and a listener for one name coexist by construction.
//
// Fails closed both ways; the fire path takes no lock and a depth cap stops re-entry cycles.

#ifndef CK2NET_ACTION_H
#define CK2NET_ACTION_H

#ifdef __cplusplus
extern "C" {
#endif

#define CK2NET_ACTION_API_VERSION 2

enum
{
    CK2NET_ACTION_BOUND = 0,
    CK2NET_ACTION_REFUSED = 1, // a missing function, a version mismatch, a second engine
};

enum
{
    CK2NET_ACTION_REGISTERED = 1,
    CK2NET_ACTION_REFUSED_REGISTRATION = 0,
};

enum
{
    CK2NET_ACTION_NAME_MAX = 128,
    CK2NET_ACTION_MOD_MAX = 64,
    CK2NET_ACTION_MAX_LISTENERS = 256,
    CK2NET_ACTION_MAX_DEPTH = 8,
};

enum
{
    CK2NET_ACTION_LOG_INFO = 0,
    CK2NET_ACTION_LOG_WARNING = 1,
    CK2NET_ACTION_LOG_ERROR = 2,
};

typedef struct Ck2NetActionEngine
{
    int version; // CK2NET_ACTION_API_VERSION

    void* (*lookup)(const char* name);

    void* (*resolveScope)(void* context);

    void (*log)(int level, const char* text);

    // Appends one event pointer to a vector built like the on_action's events list (+0x60).
    // The plugin passes the engine's push_back; a harness may pass a stand-in. Returns 1 when
    // the value was appended, 0 when the push could not run - the caller must not report success.
    int (*pushBack)(void* vector, void* event);

    // The rest of the hook chain. A body must never call it; only the detour does.
    void (*original)(void* action, void* context);
} Ck2NetActionEngine;

// Validates once. Fails closed on a version mismatch, a missing pointer or a second engine.
int Ck2NetAction_Initialize(const Ck2NetActionEngine* engine);

// Registers one body under one action name; listeners sharing a name run in registration
// order. `body` is Cdecl void(character, actionNameUtf8, state).
int Ck2NetAction_Register(const char* modId, const char* name, void* body, void* state,
                          void (*releaseState)(void* state));

// Appends one engine event object to the action's own events list (the vector at +0x60 that
// COnAction::Fire walks in order). The list keeps every entry the parse resolved; the new one
// goes after them, so the engine evaluates its own trigger (+0xF8) exactly as a parsed entry.
int Ck2NetAction_AddEvent(const char* name, void* event);

void __cdecl Ck2NetAction_Fire(void* action, void* context);

int Ck2NetAction_Shutdown(void);

int Ck2NetAction_LiveCount(void);
int Ck2NetAction_MaxDepth(void);

#ifdef __cplusplus
}
#endif

#endif // CK2NET_ACTION_H
