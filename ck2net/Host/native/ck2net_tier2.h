// Ck2NetTier2: Check/Do through the engine's own parser.
//
// A bare name the precedence leaves to the scripted table is evaluated as the parsed block in
// a clone of the caller's context; anything else takes the text path. The text owner is
// single-use because the parse consumes its string.

#ifndef CK2NET_TIER2_H
#define CK2NET_TIER2_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CK2NET_TIER2_API_VERSION 2

enum
{
    CK2NET_TIER2_LOG_INFO = 0,
    CK2NET_TIER2_LOG_WARNING = 1,
    CK2NET_TIER2_LOG_ERROR = 2,
};

typedef struct Ck2NetTier2Engine
{
    int version; // CK2NET_TIER2_API_VERSION

    void** triggerVtable;
    void** effectVtable;
    void** contextVtable; // 0x140FF6C78, the evaluation context's class

    void (*ctorTrigger)(void* self, int id);
    void (*ctorEffect)(void* self, void* arg0, void* arg1, void* arg2);

    void (*parseTrigger)(void* owner);
    void (*parseEffect)(void* block);

    void* (*alloc)(size_t size);
    void (*free)(void* block);
    void* (*assignString)(void* text, const void* source, size_t length);

    void (*cloneContext)(void* destination, const void* source, int deep);
    void (*destroyContext)(void* context);
    void (*setCharacter)(void* context, void* character);

    int (*keyName)(unsigned int id, char* buffer, size_t capacity);

    void (*log)(int level, const char* text);

    // ---- v2 additions. APPEND-ONLY: a version 1 host's struct ends at `log`. ----
    void* (*scriptedTriggerTable)(void);
    void* (*scriptedTriggerByName)(void* table, void* nameString);
    void* (*scriptedEffectTable)(void);
    void* (*scriptedEffectByName)(void* table, void* nameString);
    void** scriptedTriggerVtable;
    void** scriptedEffectVtable;
    void (*evaluateStoredTrigger)(void* self, void* context);
    void (*executeStoredEffect)(void* self, void* context);

    unsigned int (*technologyCount)(void);
    void* (*technologyAt)(unsigned int index);
    unsigned char (*nameEquals)(void* nameField, const char* text);
    void** traitRegistryCell;
    void* (*traitFind)(void* registry, void* nameString);
} Ck2NetTier2Engine;

// Validates once, version first. Fails closed; a reload may offer the same engine.
int Ck2NetTier2_Initialize(const Ck2NetTier2Engine* engine);

enum
{
    CK2NET_TIER2_BOUND = 0,
    CK2NET_TIER2_REFUSED = 1,
};

// context is the caller's live evaluation context; null refuses with one line of ours.
unsigned char Ck2NetTier2_Check(void* context, void* character, const char* text,
                                const char* modId);
void Ck2NetTier2_Do(void* context, void* character, const char* text, const char* modId);

int Ck2NetTier2_Effect(void* context, void* character, const char* text, const char* modId);

// Census entries: the parse's verdict without evaluation. ParseEffect: 1 block, 0 no clause,
// -1 sentinel 0x363f, -2 fault.
enum
{
    CK2NET_TIER2_STATUS_OK = 0,
    CK2NET_TIER2_STATUS_NONE = 1,
    CK2NET_TIER2_STATUS_FAULT = 2,
};
unsigned char Ck2NetTier2_CheckOut(void* context, void* character, const char* text,
                                   const char* modId, int* accepted, int* keyId, int* status);
int Ck2NetTier2_ParseEffect(const char* text, const char* modId, int* accepted, int* keyId);

// 1 when the bare name resolves to a loaded scripted trigger (side 0) or effect (side 1) through
// the same precedence and lookup Check/Do use; 0 when it names none; -1 when the path is not
// wired or the lookup faults. Used by an override registration to resolve a .txt scripted key.
int Ck2NetTier2_IsScriptedKey(const char* name, int side);

#ifdef __cplusplus
}
#endif

#endif // CK2NET_TIER2_H
