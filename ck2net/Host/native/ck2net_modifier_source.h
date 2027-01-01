// Ck2NetModifierSource: the computed source blocks the character recalculation pushes into a
// character's modifier totals for the registered modifier providers.
//
// The engine's recalculation (0x1401B9300) resets the record's total block and sums every
// source itself. This module runs after that call: it asks every registered provider for the
// character's contributions, materialises each (name, block) as one 0x398 source block of the
// engine's base modifier class, pushes the block into the total block's source vector
// (record+0x614+0x10) and adds its slots into the total (record+0x63c+4*slot). A block the
// vector took is owned by the engine's own vector clear from then on (the next recalculation
// releases it through vtable +0x58); a block the vector refused is released here.
//
// The engine half is filled from CK2AL by the plugin and with stand-ins by the harness.

#ifndef CK2NET_MODIFIER_SOURCE_H
#define CK2NET_MODIFIER_SOURCE_H

#include <stddef.h>

#ifdef __cplusplus
#include <type_traits>
extern "C" {
#endif

#define CK2NET_MODIFIER_SOURCE_API_VERSION 1

enum
{
    CK2NET_MODIFIER_SOURCE_SLOTS = 191,
    // Bounds one recalculation's collected contributions so a runaway provider cannot grow
    // the stack buffer without limit; the overflow is one log line.
    CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS = 4096,
};

// Every callback runs on the thread whose character is being recalculated. None of them is
// called concurrently for the same record by this module.
typedef struct Ck2NetModifierSourceEngine
{
    int version; // CK2NET_MODIFIER_SOURCE_API_VERSION

    // operator_new(0x398): the engine's allocator for one base modifier block.
    void* (*allocateBlock)(void);
    // The engine's block ctor (0x14086CD20) on that memory with the modifier name: the base
    // class vtable 0x141076BA0, the display name at +0x348 localised from the key (falling
    // back to the key), the key at +0x368, zero slots and an empty source vector.
    void (*constructBlock)(void* block, const char* name);
    // The engine's virtual release for a block that was not pushed (vtable +0x58, the call
    // the total block's vector clear makes).
    void (*releaseBlock)(void* block);
    // The engine's pointer push_back on the total block's source vector.
    void (*pushSource)(void* blockVector, void* block);

    void (*log)(int level, const char* text);
} Ck2NetModifierSourceEngine;

enum
{
    CK2NET_MODIFIER_SOURCE_BOUND = 0,
    CK2NET_MODIFIER_SOURCE_REFUSED = 1,
};

// Validates the engine half and binds it. Re-initialisation replaces the bound engine (a
// reload replays the load); a version mismatch, a null block callback or a null log is
// refused. Answers a CK2NET_MODIFIER_SOURCE_* code.
int Ck2NetModifierSource_Initialize(const Ck2NetModifierSourceEngine* engine);

// Asks every registered modifier provider for the character's contributions and adds them
// to the character record's total block. Call it after the engine's recalculation has run
// for that character: the original's reset and sum must already be done. Answers the number
// of source blocks pushed. One source block per (character, name): a later contribution for
// the same name is merged into the block already pushed. Thread-safe across characters; a
// re-entrant call on the same thread (a provider that triggers a recalculation) answers 0.
int Ck2NetModifierSource_Contribute(void* character);

#ifdef __cplusplus
}
static_assert(std::is_standard_layout<Ck2NetModifierSourceEngine>::value,
              "Ck2NetModifierSourceEngine is standard-layout");
static_assert(std::is_trivially_copyable<Ck2NetModifierSourceEngine>::value,
              "Ck2NetModifierSourceEngine is trivially copyable");
#endif

#endif // CK2NET_MODIFIER_SOURCE_H
