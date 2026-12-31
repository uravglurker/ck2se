// Ck2NetModifier: has/add/remove a character modifier and read or change its expiry through
// the engine's own bodies (add 0x1401B8160, remove 0x1401B8410).

#ifndef CK2NET_MODIFIER_H
#define CK2NET_MODIFIER_H

#include <stddef.h>

#ifdef __cplusplus
#include <type_traits>
extern "C" {
#endif

#define CK2NET_MODIFIER_API_VERSION 2

enum
{
    CK2NET_MODIFIER_LOG_INFO = 0,
    CK2NET_MODIFIER_LOG_WARNING = 1,
    CK2NET_MODIFIER_LOG_ERROR = 2,
};

// The engine half, filled from CK2AL by the plugin and with stand-ins by the harness.
typedef struct Ck2NetModifierEngine
{
    int version; // CK2NET_MODIFIER_API_VERSION

    void* modifierManager;
    void* modifierFind;
    void* addModifier;
    void* removeModifier;

    void (*log)(int level, const char* text);

    void** addEffectVtable;
    void** removeEffectVtable;
    void* addEffectExecute;
    void* removeEffectExecute;

    // Appended at API version 2 (optional for Has/Add/Remove): the world pointer cell
    // (&DAT_141666ca0) and the current-date accessor, int* (__cdecl*)(void* world).
    void* worldPointerCell;
    void* currentDate;
} Ck2NetModifierEngine;

// Validates once: a version mismatch, a null pointer, a wrong slot 12 or a second engine
// is refused through the offered engine's log.
int Ck2NetModifier_Initialize(const Ck2NetModifierEngine* engine);

enum
{
    CK2NET_MODIFIER_BOUND = 0,
    CK2NET_MODIFIER_REFUSED = 1,
};

// The four ABI entries (docs/ABI.md entries 40-43), Cdecl. The name is the script key; an
// empty, destroyed or record-less character answers 0. Add: `days` 0 or less is permanent
// (the engine's own negative encoding), so "expires now" is 1.
unsigned char Ck2NetModifier_Has(void* character, const char* name);
unsigned char Ck2NetModifier_Add(void* character, const char* name, int days,
                                 unsigned char hidden);
// add_character_modifier's `inherit` field: the same add with the instance's +0x1C byte set
// (parse 0x140565EC0#L17, apply 0x140566A10#L55, per-instance store 0x1401B8160#L88).
unsigned char Ck2NetModifier_AddWith(void* character, const char* name, int days,
                                     unsigned char hidden, unsigned char inherit);
unsigned char Ck2NetModifier_Remove(void* character, const char* name);
unsigned char Ck2NetModifier_RemoveAll(void* character);

// The three duration entries (docs/ABI.md entries 217-219), Cdecl. The expiry is the int at
// entry+0x18; at or below the 1.1.1 sentinel 0x29C77F8 the modifier never expires.
// DaysLeft writes -2 to *outDays first, then -1 for a permanent modifier or the remaining
// whole days clamped at 0, and answers 1 held / 0 not held or refused.
unsigned char Ck2NetModifier_DaysLeft(void* character, const char* name, int* outDays);
// ReduceDays subtracts days (>= 1) from a timed modifier's expiry, removes the modifier
// through the engine remove body when the new expiry is at or before now or the sentinel,
// and answers 1 changed, 2 removed, 3 permanent untouched, 0 refused.
int Ck2NetModifier_ReduceDays(void* character, const char* name, int days, int* outDays);
// ExtendDays adds days (>= 1) to a timed modifier's expiry while it stays at or below the
// last exact date word (446453376); answers 1 changed, 3 permanent untouched, 0 refused.
int Ck2NetModifier_ExtendDays(void* character, const char* name, int days, int* outDays);

#ifdef __cplusplus
}
static_assert(std::is_standard_layout<Ck2NetModifierEngine>::value,
              "Ck2NetModifierEngine is standard-layout");
static_assert(std::is_trivially_copyable<Ck2NetModifierEngine>::value,
              "Ck2NetModifierEngine is trivially copyable");
#endif

#endif // CK2NET_MODIFIER_H
