// Ck2NetModifierProvider: the modifier providers a mod registers at Configure, kept in
// registration order so the character recalculation can ask each one for its contributions.
//
// The body is a managed thunk. It answers the contributions of one character by calling the
// sink once per (modifier definition name, block): the name is UTF-8 and nul-terminated, the
// block is the 191 built-in slots in slot order as the engine's x1000 ints. Both pointers are
// valid for that one call only.

#ifndef CK2NET_MODIFIER_PROVIDER_H
#define CK2NET_MODIFIER_PROVIDER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum
{
    CK2NET_MODIFIER_PROVIDER_SLOTS = 191,
    CK2NET_MODIFIER_PROVIDER_ID_MAX = 511,
    CK2NET_MODIFIER_PROVIDER_MAX = 64,
};

enum
{
    CK2NET_MODIFIER_PROVIDER_REGISTERED = 1,
    CK2NET_MODIFIER_PROVIDER_REFUSED = 0,   // a null mod id, id or body
    CK2NET_MODIFIER_PROVIDER_DUPLICATE = -1, // the same mod already registered this id
    CK2NET_MODIFIER_PROVIDER_FULL = -2,      // CK2NET_MODIFIER_PROVIDER_MAX providers stand
};

// One contribution of one provider. Called by the body, never by the registry.
typedef void(__cdecl* Ck2NetModifierProviderSink)(void* sinkState, const char* name,
                                                  const int* milli);

// The managed provider body: Cdecl int(character, state, sink, sinkState), answering the
// number of contributions it delivered. The character is the engine object (null is the
// empty handle), the state is the one handed to Register.
typedef int(__cdecl* Ck2NetModifierProviderBody)(void* character, void* state,
                                                 Ck2NetModifierProviderSink sink,
                                                 void* sinkState);

// Records one provider under the pair (modId, id). The registry copies both strings and never
// owns or releases body or state. Answers a CK2NET_MODIFIER_PROVIDER_* code.
int Ck2NetModifierProvider_Register(const char* modId, const char* id, void* body, void* state);

// The registered providers in registration order.
int Ck2NetModifierProvider_Count(void);
// 1 when index is in range, writing the pair and the body/state; the strings stay valid for
// the process. 0 otherwise, writing nothing.
int Ck2NetModifierProvider_At(int index, const char** modId, const char** id, void** body,
                              void** state);

// Drops every provider. The game has no unregister; this is the harness reset.
void Ck2NetModifierProvider_Reset(void);

#ifdef __cplusplus
}
#endif

#endif // CK2NET_MODIFIER_PROVIDER_H
