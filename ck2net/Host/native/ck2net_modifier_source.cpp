// Ck2NetModifierSource: see ck2net_modifier_source.h. The engine layout is the record, its
// total block at record+0x614 and the base modifier block (191 int slots at +0x28, source
// vector at +0x10, collapse +0x390, has-value +0x391). Every block the vector takes is the
// engine's to free; nothing here keeps a pointer across a recalculation.

#include "ck2net_modifier_source.h"

#include "ck2net_modifier_provider.h"

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
    constexpr std::size_t kCharacterRecordOffset = 0x28;

    // The character record's cached total block (0x1401B2230#L157; block at record+0x614).
    constexpr std::size_t kTotalBlockOffset = 0x614;
    constexpr std::size_t kBlockSlotOffset = 0x28;          // i32[191]
    constexpr std::size_t kBlockSourceVectorOffset = 0x10;  // {begin, end, capacity}
    constexpr std::size_t kBlockCollapseOffset = 0x390;     // 1 = do not push sources of its own
    constexpr std::size_t kBlockHasValueOffset = 0x391;     // 0 = the slots hold values
    constexpr std::size_t kTotalSlotOffset = kTotalBlockOffset + kBlockSlotOffset;             // 0x63c
    constexpr std::size_t kTotalSourceVectorOffset = kTotalBlockOffset + kBlockSourceVectorOffset; // 0x624
    constexpr std::size_t kVectorEndOffset = kTotalSourceVectorOffset + 8;

    // The effective fertility/health the recalculation rewrites after summing (0x1401B9300#L1102-L1116).
    constexpr std::size_t kRecordBaseFertilityOffset = 0x194;
    constexpr std::size_t kRecordFertilityOffset = 0x198;
    constexpr std::size_t kRecordBaseHealthOffset = 0x19c;
    constexpr std::size_t kRecordHealthOffset = 0x1a0;

    constexpr int kFertilitySlot = 90;         // total block +0x190
    constexpr int kHealthSlot = 91;            // total block +0x194
    constexpr int kFertilityPenaltySlot = 155; // total block +0x294
    constexpr int kHealthPenaltySlot = 156;    // total block +0x298

    // Bound once at plugin load, before the recalculation detour exists: the hot path copies
    // the engine lock-free after the bound flag; only a reload re-binds.
    std::mutex g_engineMutex;
    Ck2NetModifierSourceEngine g_engine = {};
    std::atomic<bool> g_bound{false};

    // A recalculation hook already dispatching providers on this thread: a provider that
    // triggers a recalculation gets no second dispatch instead of recursing.
    thread_local int g_depth = 0;

    void LogWith(const Ck2NetModifierSourceEngine& engine, int level, const char* text) noexcept
    {
        if (engine.log != nullptr && text != nullptr)
            engine.log(level, text);
    }

    void LogLine(const Ck2NetModifierSourceEngine& engine, int level, const char* format,
                 ...) noexcept
    {
        if (engine.log == nullptr || format == nullptr)
            return;
        char text[512];
        va_list arguments;
        va_start(arguments, format);
        const int written = std::vsnprintf(text, sizeof(text), format, arguments);
        va_end(arguments);
        if (written < 0)
            return;
        text[sizeof(text) - 1] = '\0';
        engine.log(level, text);
    }

    // Every engine memory read of a record-derived address goes through SEH: a dead or foreign
    // pointer must refuse rather than fault the recalculation.
    bool ReadMemory(const void* base, std::size_t offset, void* out, std::size_t size) noexcept
    {
        if (base == nullptr || out == nullptr)
            return false;
        __try
        {
            std::memcpy(out, static_cast<const unsigned char*>(base) + offset, size);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
        return true;
    }

    struct Contribution
    {
        std::string name;
        int milli[CK2NET_MODIFIER_SOURCE_SLOTS] = {};
    };

    struct RecalcContext
    {
        std::vector<Contribution> contributions;
        bool overflowed = false;
        bool collectFailed = false;
    };

    // The sink the providers deliver (name, slots) to: copies both for this recalculation.
    void __cdecl CollectContribution(void* sinkState, const char* name, const int* milli) noexcept
    {
        auto* context = static_cast<RecalcContext*>(sinkState);
        if (context == nullptr || context->overflowed || context->collectFailed)
            return;
        if (name == nullptr || name[0] == '\0' || milli == nullptr)
            return;
        if (context->contributions.size() >= CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS)
        {
            context->overflowed = true;
            return;
        }
        try
        {
            Contribution contribution;
            contribution.name.assign(name);
            std::memcpy(contribution.milli, milli, sizeof(contribution.milli));
            context->contributions.push_back(std::move(contribution));
        }
        catch (...)
        {
            context->collectFailed = true;
        }
    }

    struct DerivedTouched
    {
        bool fertility = false;
        bool health = false;
    };

    void TouchDerived(int slot, int value, DerivedTouched& touched) noexcept
    {
        if (value == 0)
            return;
        if (slot == kFertilitySlot || slot == kFertilityPenaltySlot)
            touched.fertility = true;
        else if (slot == kHealthSlot || slot == kHealthPenaltySlot)
            touched.health = true;
    }

    // Rewrites the fields the original recalculation derives from the total block
    // (0x1401B9300#L1102-L1116): base + slot + min(penalty slot, 0).
    void RecomputeDerived(void* record, const int* totalSlots, const DerivedTouched& touched) noexcept
    {
        int baseFertility = 0;
        int baseHealth = 0;
        ReadMemory(record, kRecordBaseFertilityOffset, &baseFertility, sizeof(baseFertility));
        ReadMemory(record, kRecordBaseHealthOffset, &baseHealth, sizeof(baseHealth));
        if (touched.fertility)
        {
            int penalty = totalSlots[kFertilityPenaltySlot];
            if (penalty > 0)
                penalty = 0;
            const int effective = baseFertility + totalSlots[kFertilitySlot] + penalty;
            __try
            {
                std::memcpy(static_cast<unsigned char*>(record) + kRecordFertilityOffset,
                            &effective, sizeof(effective));
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
            }
        }
        if (touched.health)
        {
            int penalty = totalSlots[kHealthPenaltySlot];
            if (penalty > 0)
                penalty = 0;
            const int effective = baseHealth + totalSlots[kHealthSlot] + penalty;
            __try
            {
                std::memcpy(static_cast<unsigned char*>(record) + kRecordHealthOffset,
                            &effective, sizeof(effective));
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
            }
        }
    }

    int Materialise(const Ck2NetModifierSourceEngine& engine, void* record,
                    const std::vector<Contribution>& contributions)
    {
        auto* recordBytes = static_cast<unsigned char*>(record);
        int* totalSlots = reinterpret_cast<int*>(recordBytes + kTotalSlotOffset);
        std::unordered_map<std::string, void*> materialised;
        materialised.reserve(contributions.size());
        DerivedTouched touched;
        int pushed = 0;

        for (const Contribution& contribution : contributions)
        {
            const auto found = materialised.find(contribution.name);
            if (found != materialised.end())
            {
                // One source block per (character, name): a later contribution for the same
                // name merges into the block already pushed so the line shows the sum.
                int* blockSlots =
                    reinterpret_cast<int*>(static_cast<unsigned char*>(found->second) +
                                           kBlockSlotOffset);
                for (int slot = 0; slot < CK2NET_MODIFIER_SOURCE_SLOTS; ++slot)
                {
                    const int value = contribution.milli[slot];
                    if (value == 0)
                        continue;
                    blockSlots[slot] += value;
                    totalSlots[slot] += value;
                    TouchDerived(slot, value, touched);
                }
                continue;
            }

            void* block = engine.allocateBlock();
            if (block == nullptr)
            {
                LogLine(engine, 2, "modifier source: no block memory for '%s' - skipped",
                        contribution.name.c_str());
                continue;
            }
            engine.constructBlock(block, contribution.name.c_str());
            std::memcpy(static_cast<unsigned char*>(block) + kBlockSlotOffset,
                        contribution.milli, sizeof(contribution.milli));
            static_cast<unsigned char*>(block)[kBlockHasValueOffset] = 0;
            static_cast<unsigned char*>(block)[kBlockCollapseOffset] = 1;

            void* endBefore = nullptr;
            void* endAfter = nullptr;
            ReadMemory(record, kVectorEndOffset, &endBefore, sizeof(endBefore));
            engine.pushSource(recordBytes + kTotalSourceVectorOffset, block);
            ReadMemory(record, kVectorEndOffset, &endAfter, sizeof(endAfter));
            if (endAfter == endBefore)
            {
                // The vector did not take the block; release it here so a refused push leaks
                // nothing and the total stays equal to the lines.
                engine.releaseBlock(block);
                LogLine(engine, 2,
                        "modifier source: the total's source vector refused '%s' - skipped",
                        contribution.name.c_str());
                continue;
            }

            for (int slot = 0; slot < CK2NET_MODIFIER_SOURCE_SLOTS; ++slot)
            {
                const int value = contribution.milli[slot];
                if (value == 0)
                    continue;
                totalSlots[slot] += value;
                TouchDerived(slot, value, touched);
            }
            materialised.emplace(contribution.name, block);
            ++pushed;
        }

        RecomputeDerived(record, totalSlots, touched);
        return pushed;
    }
}

int Ck2NetModifierSource_Initialize(const Ck2NetModifierSourceEngine* engine)
{
    if (engine == nullptr)
        return CK2NET_MODIFIER_SOURCE_REFUSED;
    Ck2NetModifierSourceEngine copy = *engine;
    if (copy.version != CK2NET_MODIFIER_SOURCE_API_VERSION)
    {
        LogWith(copy, 2, "modifier source: the engine interface version is not supported - "
                         "the recalc hook is not wired");
        return CK2NET_MODIFIER_SOURCE_REFUSED;
    }
    if (copy.allocateBlock == nullptr || copy.constructBlock == nullptr ||
        copy.releaseBlock == nullptr || copy.pushSource == nullptr)
    {
        LogWith(copy, 2, "modifier source: the block allocation, ctor, release or vector push "
                         "did not resolve - the recalc hook is not wired");
        return CK2NET_MODIFIER_SOURCE_REFUSED;
    }
    if (copy.log == nullptr)
        return CK2NET_MODIFIER_SOURCE_REFUSED;
    {
        std::lock_guard<std::mutex> lock(g_engineMutex);
        g_bound.store(false, std::memory_order_release);
        g_engine = copy;
    }
    g_bound.store(true, std::memory_order_release);
    return CK2NET_MODIFIER_SOURCE_BOUND;
}

int Ck2NetModifierSource_Contribute(void* character)
{
    if (!g_bound.load(std::memory_order_acquire))
        return 0;
    const Ck2NetModifierSourceEngine engine = g_engine;

    void* record = nullptr;
    if (!ReadMemory(character, kCharacterRecordOffset, &record, sizeof(record)) ||
        record == nullptr)
        return 0;

    const int providers = Ck2NetModifierProvider_Count();
    if (providers <= 0)
        return 0;

    if (g_depth > 0)
    {
        LogLine(engine, 1, "modifier source: a provider re-entered the character recalculation - "
                           "its contributions are skipped this pass");
        return 0;
    }
    struct DepthGuard
    {
        DepthGuard() { ++g_depth; }
        ~DepthGuard() { --g_depth; }
    } guard;

    try
    {
        RecalcContext context;
        for (int index = 0; index < providers; ++index)
        {
            void* body = nullptr;
            void* state = nullptr;
            if (Ck2NetModifierProvider_At(index, nullptr, nullptr, &body, &state) == 0)
                continue;
            const auto call = reinterpret_cast<Ck2NetModifierProviderBody>(body);
            if (call == nullptr)
                continue;
            static_cast<void>(call(character, state, &CollectContribution, &context));
        }
        if (context.collectFailed)
        {
            LogLine(engine, 2, "modifier source: out of memory while collecting contributions - "
                               "the collected ones are dropped");
            return 0;
        }
        if (context.overflowed)
            LogLine(engine, 2, "modifier source: more than %d contributions for one character - "
                               "the extra ones are dropped",
                    CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS);
        if (context.contributions.empty())
            return 0;
        return Materialise(engine, record, context.contributions);
    }
    catch (...)
    {
        LogLine(engine, 2, "modifier source: out of memory while adding contributions - the "
                           "remaining ones are dropped");
        return 0;
    }
}
