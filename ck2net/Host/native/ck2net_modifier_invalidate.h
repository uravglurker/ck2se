// Ck2NetModifierInvalidate: request a character's modifier recalculation through the engine's
// own dirty flush (0x1401B8100).
//
// A character's stat totals are a cache: the recalculation (0x1401B9300) sums every source
// block into record+0x614 and the readers read that cached block. The recalculation runs only
// when the stale bit record+0xd6d & 0x10 is set, and the flush runs it only when the bit is set
// (0x1401B8100#L17-L20). The engine's own add and remove writers set the bit and the companion
// character+0x1c8 byte and leave the flush to the daily update (0x1401B8160#L113-L118,
// 0x1401B8410#L42-L49). This module does both: set the bit, set the companion byte, call the
// flush, so the totals are rebuilt in the same call chain.
//
// The engine half is filled from CK2AL by the plugin and with stand-ins by the harness.

#ifndef CK2NET_MODIFIER_INVALIDATE_H
#define CK2NET_MODIFIER_INVALIDATE_H

#include <stddef.h>

#ifdef __cplusplus
#include <type_traits>
extern "C" {
#endif

#define CK2NET_MODIFIER_INVALIDATE_API_VERSION 1

typedef struct Ck2NetModifierInvalidateEngine
{
    int version; // CK2NET_MODIFIER_INVALIDATE_API_VERSION

    // 0x1401B8100: bool __cdecl(void* character). Creates the character's record when it has
    // none, answers whether the stale bit was set and runs the recalculation only when it was.
    void* flush;

    void (*log)(int level, const char* text);
} Ck2NetModifierInvalidateEngine;

enum
{
    CK2NET_MODIFIER_INVALIDATE_BOUND = 0,
    CK2NET_MODIFIER_INVALIDATE_REFUSED = 1,
};

// Validates once and copies the struct: a version mismatch, a null flush or log is refused
// through the offered engine's log. The caller's struct need not outlive the call.
int Ck2NetModifierInvalidate_Initialize(const Ck2NetModifierInvalidateEngine* engine);

// The InvalidateModifiers entry (docs/ABI.md entry 215), Cdecl. Answers 1 only when the request
// was accepted and the flush ran the recalculation: a live character with a record, the stale
// bit set and the flush called without a fault. An empty, dead or record-less character, an
// unwired engine, a write or a flush that faulted answers 0 and one log line; a refused call
// changes nothing.
unsigned char Ck2NetModifier_Invalidate(void* character);

#ifdef __cplusplus
}
static_assert(std::is_standard_layout<Ck2NetModifierInvalidateEngine>::value,
              "Ck2NetModifierInvalidateEngine is standard-layout");
static_assert(std::is_trivially_copyable<Ck2NetModifierInvalidateEngine>::value,
              "Ck2NetModifierInvalidateEngine is trivially copyable");
#endif

#endif // CK2NET_MODIFIER_INVALIDATE_H
