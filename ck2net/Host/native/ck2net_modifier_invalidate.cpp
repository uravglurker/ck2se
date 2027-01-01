// Ck2NetModifierInvalidate: see ck2net_modifier_invalidate.h. Three plain writes and one engine
// call; every memory read and the flush sit in SEH so a dead or foreign handle refuses.

#include "ck2net_modifier_invalidate.h"

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace
{
    constexpr std::size_t kCharacterRecordOffset = 0x28;
    constexpr std::size_t kCharacterValidityFlagsOffset = 0x1e9;
    constexpr unsigned char kCharacterValidBit = 2;
    // The companion byte the engine's own add and remove writers set (0x1401B8160#L118,
    // 0x1401B8410#L49).
    constexpr std::size_t kCharacterDirtyCompanionOffset = 0x1c8;
    // The stale bit the engine's writers set and the recalculation clears (0x1401B8160#L115,
    // 0x1401B9300#L87).
    constexpr std::size_t kRecordStaleFlagsOffset = 0xd6d;
    constexpr unsigned char kRecordStaleBit = 0x10;

    // Bound once at plugin load, before the entry is handed to the host: the call path copies
    // the engine lock-free after the bound flag; only a reload re-binds.
    std::mutex g_engineMutex;
    Ck2NetModifierInvalidateEngine g_engine = {};
    std::atomic<bool> g_bound{false};

    enum Refusal
    {
        kRefusalNotLive = 1,
        kRefusalNoRecord,
        kRefusalWriteFault,
        kRefusalFlushFault,
        kRefusalFlushDidNotRun,
    };

    constexpr int kSaidSlots = 8;
    int g_saidReasons[kSaidSlots] = {};
    int g_saidCursor = 0;

    void LogTo(const Ck2NetModifierInvalidateEngine& engine, int level, const char* text) noexcept
    {
        if (engine.log != nullptr && text != nullptr)
            engine.log(level, text);
    }

    void LogFormat(const Ck2NetModifierInvalidateEngine& engine, int level, const char* format,
                   ...) noexcept
    {
        if (engine.log == nullptr || format == nullptr)
            return;
        char text[384];
        va_list arguments;
        va_start(arguments, format);
        const int written = std::vsnprintf(text, sizeof(text), format, arguments);
        va_end(arguments);
        if (written < 0)
            return;
        text[sizeof(text) - 1] = '\0';
        engine.log(level, text);
    }

    // A refusal is one line: the same refusal repeated in a loop does not fill the log.
    bool ShouldSay(int reason) noexcept
    {
        for (int index = 0; index < kSaidSlots; ++index)
            if (g_saidReasons[index] == reason)
                return false;
        g_saidReasons[g_saidCursor] = reason;
        g_saidCursor = (g_saidCursor + 1) % kSaidSlots;
        return true;
    }

    template <typename T>
    bool SafeRead(const void* base, std::size_t offset, T& out) noexcept
    {
        out = T{};
        if (base == nullptr)
            return false;
        __try
        {
            std::memcpy(&out, static_cast<const unsigned char*>(base) + offset, sizeof(T));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
        return true;
    }

    template <typename T>
    bool SafeWrite(void* base, std::size_t offset, T value) noexcept
    {
        if (base == nullptr)
            return false;
        __try
        {
            std::memcpy(static_cast<unsigned char*>(base) + offset, &value, sizeof(T));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
        return true;
    }

    bool Alive(const void* character) noexcept
    {
        unsigned char flags = 0;
        if (!SafeRead(character, kCharacterValidityFlagsOffset, flags))
            return false;
        return (flags & kCharacterValidBit) != 0;
    }

    void* Record(const void* character) noexcept
    {
        void* record = nullptr;
        SafeRead(character, kCharacterRecordOffset, record);
        return record;
    }
}

int Ck2NetModifierInvalidate_Initialize(const Ck2NetModifierInvalidateEngine* engine)
{
    if (engine == nullptr)
        return CK2NET_MODIFIER_INVALIDATE_REFUSED;
    if (engine->version != CK2NET_MODIFIER_INVALIDATE_API_VERSION)
    {
        LogTo(*engine, 2, "ck2net: the modifier invalidation engine version is not supported - "
                          "InvalidateModifiers stays inert");
        return CK2NET_MODIFIER_INVALIDATE_REFUSED;
    }
    if (engine->flush == nullptr)
    {
        LogTo(*engine, 2, "ck2net: the modifier invalidation engine has no dirty flush - "
                          "InvalidateModifiers stays inert");
        return CK2NET_MODIFIER_INVALIDATE_REFUSED;
    }
    if (engine->log == nullptr)
        return CK2NET_MODIFIER_INVALIDATE_REFUSED;
    {
        std::lock_guard<std::mutex> lock(g_engineMutex);
        g_bound.store(false, std::memory_order_release);
        g_engine = *engine;
    }
    g_bound.store(true, std::memory_order_release);
    return CK2NET_MODIFIER_INVALIDATE_BOUND;
}

unsigned char Ck2NetModifier_Invalidate(void* character)
{
    if (!g_bound.load(std::memory_order_acquire))
        return 0;
    const Ck2NetModifierInvalidateEngine engine = g_engine;

    if (character == nullptr || !Alive(character))
    {
        if (ShouldSay(kRefusalNotLive))
            LogFormat(engine, 1, "InvalidateModifiers: the character is empty or not live - "
                                 "nothing was requested");
        return 0;
    }
    void* record = Record(character);
    if (record == nullptr)
    {
        if (ShouldSay(kRefusalNoRecord))
            LogFormat(engine, 1, "InvalidateModifiers: the character has no record, so it has "
                                 "no modifier total to rebuild - nothing was requested");
        return 0;
    }

    unsigned char stale = 0;
    if (!SafeRead(record, kRecordStaleFlagsOffset, stale) ||
        !SafeWrite(record, kRecordStaleFlagsOffset,
                   static_cast<unsigned char>(stale | kRecordStaleBit)) ||
        !SafeWrite(character, kCharacterDirtyCompanionOffset, static_cast<unsigned char>(1)))
    {
        if (ShouldSay(kRefusalWriteFault))
            LogFormat(engine, 2, "InvalidateModifiers: the record's stale bit or the companion "
                                 "byte could not be written - no recalculation was requested");
        return 0;
    }

    using FlushFn = unsigned char(__cdecl*)(void*);
    auto flush = reinterpret_cast<FlushFn>(engine.flush);
    unsigned char ran = 0;
    unsigned long fault = 0;
    __try
    {
        ran = flush(character);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        fault = GetExceptionCode();
        ran = 0;
    }
    if (fault != 0)
    {
        if (ShouldSay(kRefusalFlushFault))
            LogFormat(engine, 2, "InvalidateModifiers: the engine dirty flush faulted "
                                 "(exception 0x%08lx) - the totals were not rebuilt in this call",
                      fault);
        return 0;
    }
    if (ran == 0)
    {
        if (ShouldSay(kRefusalFlushDidNotRun))
            LogFormat(engine, 2, "InvalidateModifiers: the engine dirty flush did not find the "
                                 "stale bit set - no recalculation ran in this call");
        return 0;
    }
    return 1;
}
