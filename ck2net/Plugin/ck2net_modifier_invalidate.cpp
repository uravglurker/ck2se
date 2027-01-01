// Character.InvalidateModifiers (ABI 229): a character's stat totals are a cache that the
// engine's recalculation (0x1401B9300) rebuilds only when the record's stale bit is set and the
// dirty flush (0x1401B8100) runs. The entry sets the bit and the companion byte, then calls the
// flush, so a mod sees the new total in the same call chain.
//
// The totals are engine state: a call off the game thread is refused with one line, as the
// scope session and me.Random are.

#include "ck2net_internal.h"

namespace ck2net_internal {

namespace {

void InvalidateLog(int level, const char* text) {
    Log(level, "%s", text != nullptr ? text : "");
}

std::atomic<bool> g_invalidateOffThreadSaid{false};

}  // namespace

bool InstallModifierInvalidation() {
    g_modifierInvalidateWired = false;
    std::uintptr_t flush = 0;
    if (!ResolveId(kIdCharacterDirtyFlush, "the character dirty flush (InvalidateModifiers)",
                   flush)) {
        Log(2, "the modifier invalidation entry is refused: the character dirty flush did not "
               "resolve - InvalidateModifiers requests nothing");
        return false;
    }
    g_modifierInvalidateEngine.version = CK2NET_MODIFIER_INVALIDATE_API_VERSION;
    g_modifierInvalidateEngine.flush = reinterpret_cast<void*>(flush);
    g_modifierInvalidateEngine.log = &InvalidateLog;
    if (Ck2NetModifierInvalidate_Initialize(&g_modifierInvalidateEngine) !=
        CK2NET_MODIFIER_INVALIDATE_BOUND) {
        Log(2, "the modifier invalidation entry is refused: Ck2NetModifierInvalidate refused the "
               "engine - InvalidateModifiers requests nothing");
        return false;
    }
    g_modifierInvalidateWired = true;
    Log(0, "character modifier invalidation: the dirty flush 0x%llx (id %llu) is wired - "
           "InvalidateModifiers requests a recalculation",
        static_cast<unsigned long long>(flush),
        static_cast<unsigned long long>(kIdCharacterDirtyFlush));
    return true;
}

unsigned char __cdecl TableInvalidateModifiers(void* character) {
    const unsigned long gameThread = g_gameThreadId.load(std::memory_order_acquire);
    if (gameThread != 0 && gameThread != GetCurrentThreadId()) {
        if (!g_invalidateOffThreadSaid.exchange(true, std::memory_order_relaxed)) {
            Log(2, "InvalidateModifiers called off the game thread - refused; nothing was "
                   "requested");
        }
        return 0;
    }
    unsigned char result = 0;
    __try {
        result = Ck2NetModifier_Invalidate(character);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Log(2, "InvalidateModifiers faulted (exception 0x%08lx) - nothing was requested",
            GetExceptionCode());
        result = 0;
    }
    return result;
}

}  // namespace ck2net_internal
