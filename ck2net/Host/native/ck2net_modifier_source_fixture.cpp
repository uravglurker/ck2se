// Ck2NetModifierSourceFixture: see the header.

#include "ck2net_modifier_source_fixture.h"

#include "ck2net_modifier_provider.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace ck2net
{
namespace
{
    constexpr std::size_t kRecordSize = 0xd70;
    constexpr std::size_t kCharacterSize = 0x1f0;
    constexpr std::size_t kBlockSize = 0x398;
    constexpr std::size_t kTotalSourceVectorOffset = 0x624;
    constexpr std::size_t kTotalSlotOffset = 0x63c;
    constexpr std::size_t kBlockSlotOffset = 0x28;

    // A {begin, end, capacity} pointer vector: the engine std::vector's MSVC layout.
    struct RawVector
    {
        void** begin = nullptr;
        void** end = nullptr;
        void** cap = nullptr;
    };

    int g_allocations = 0;
    int g_releases = 0;
    int g_pushCalls = 0;
    bool g_refusePush = false;
    std::vector<std::string> g_constructedNames;
    std::vector<std::string> g_logs;
    int g_bodyCalls = 0;
    void* g_bodyCharacter = nullptr;
    void* g_bodyState = nullptr;
    void* g_reenterCharacter = nullptr;

    void* FixtureAllocate()
    {
        auto* block = new (std::nothrow) unsigned char[kBlockSize];
        if (block == nullptr)
            return nullptr;
        std::memset(block, 0, kBlockSize);
        ++g_allocations;
        return block;
    }

    void FixtureConstruct(void* block, const char* name)
    {
        auto* bytes = static_cast<unsigned char*>(block);
        const std::uintptr_t vtable = 0x141076BA0u;
        std::memcpy(bytes, &vtable, sizeof(vtable));
        g_constructedNames.emplace_back(name != nullptr ? name : "");
        if (name != nullptr)
            std::snprintf(reinterpret_cast<char*>(bytes) + 0x348, 16, "%s", name);
        bytes[0x391] = 1; // the real ctor sets has-value 1; the module must clear it
    }

    void FixtureRelease(void* block)
    {
        if (block == nullptr)
            return;
        ++g_releases;
        delete[] static_cast<unsigned char*>(block);
    }

    void FixturePush(void* blockVector, void* block)
    {
        ++g_pushCalls;
        if (g_refusePush)
            return;
        auto* vector = static_cast<RawVector*>(blockVector);
        if (vector->end == vector->cap)
        {
            const std::size_t count = vector->end - vector->begin;
            const std::size_t capacity = count == 0 ? 8 : count * 2;
            auto** grown = new (std::nothrow) void*[capacity];
            if (grown == nullptr)
                return;
            for (std::size_t index = 0; index < count; ++index)
                grown[index] = vector->begin[index];
            delete[] vector->begin;
            vector->begin = grown;
            vector->end = grown + count;
            vector->cap = grown + capacity;
        }
        *vector->end = block;
        vector->end += 1;
    }

    void FixtureLog(int level, const char* text)
    {
        char line[640];
        std::snprintf(line, sizeof(line), "[%d] %s", level, text != nullptr ? text : "");
        g_logs.emplace_back(line);
    }

    bool FixtureLogged(const char* needle)
    {
        for (const std::string& line : g_logs)
            if (line.find(needle) != std::string::npos)
                return true;
        return false;
    }

    struct StandInRecord
    {
        alignas(16) unsigned char bytes[kRecordSize] = {};

        StandInRecord() { std::memset(bytes, 0, sizeof(bytes)); }
        ~StandInRecord() { delete[] Vector()->begin; }
        StandInRecord(const StandInRecord&) = delete;
        StandInRecord& operator=(const StandInRecord&) = delete;

        // The total block's source vector sits inline at record+0x614+0x10 {begin, end, cap}.
        RawVector* Vector()
        {
            return reinterpret_cast<RawVector*>(bytes + kTotalSourceVectorOffset);
        }
        int* TotalSlots() { return reinterpret_cast<int*>(bytes + kTotalSlotOffset); }
        void SetBase(int fertility, int health)
        {
            Place(0x194, fertility);
            Place(0x19c, health);
        }
        void SetEffective(int fertility, int health)
        {
            Place(0x198, fertility);
            Place(0x1a0, health);
        }
        int EffectiveFertility() const { return Read(0x198); }
        int EffectiveHealth() const { return Read(0x1a0); }
        int Read(std::size_t offset) const
        {
            int value = 0;
            std::memcpy(&value, bytes + offset, sizeof(value));
            return value;
        }
        void Place(std::size_t offset, int value)
        {
            std::memcpy(bytes + offset, &value, sizeof(value));
        }
        void ResetTotal() { std::memset(bytes + kTotalSlotOffset, 0, 191 * 4); }
        // The engine clear (0x14086F240): release every pushed block, then empty the vector.
        void EngineClear()
        {
            for (void** entry = Vector()->begin; entry != Vector()->end; ++entry)
                FixtureRelease(*entry);
            Vector()->end = Vector()->begin;
        }
    };

    struct StandInCharacter
    {
        alignas(16) unsigned char bytes[kCharacterSize] = {};

        explicit StandInCharacter(StandInRecord* record = nullptr)
        {
            std::memset(bytes, 0, sizeof(bytes));
            void* value = record;
            std::memcpy(bytes + 0x28, &value, sizeof(value));
        }
    };

    int BlockSlot(const void* block, int slot)
    {
        int value = 0;
        std::memcpy(&value, static_cast<const unsigned char*>(block) + kBlockSlotOffset + slot * 4,
                    sizeof(value));
        return value;
    }

    int __cdecl BodyAlphaBeta(void* character, void* state, Ck2NetModifierProviderSink sink,
                              void* sinkState)
    {
        ++g_bodyCalls;
        g_bodyCharacter = character;
        g_bodyState = state;
        if (sink == nullptr)
            return 0;
        int milli[CK2NET_MODIFIER_SOURCE_SLOTS] = {};
        milli[85] = 2000;
        milli[41] = 500;
        sink(sinkState, "cf_alpha", milli);
        std::memset(milli, 0, sizeof(milli));
        milli[90] = 200;
        milli[155] = -100;
        sink(sinkState, "cf_beta", milli);
        return 2;
    }

    int __cdecl BodyAlphaDuplicate(void*, void*, Ck2NetModifierProviderSink sink, void* sinkState)
    {
        ++g_bodyCalls;
        if (sink == nullptr)
            return 0;
        int milli[CK2NET_MODIFIER_SOURCE_SLOTS] = {};
        milli[85] = 1000;
        milli[42] = 250;
        sink(sinkState, "cf_alpha", milli);
        return 1;
    }

    int __cdecl BodyEmpty(void*, void*, Ck2NetModifierProviderSink, void*)
    {
        ++g_bodyCalls;
        return 0;
    }

    int __cdecl BodyBad(void*, void*, Ck2NetModifierProviderSink sink, void* sinkState)
    {
        ++g_bodyCalls;
        if (sink == nullptr)
            return 0;
        int milli[CK2NET_MODIFIER_SOURCE_SLOTS] = {};
        milli[0] = 99;
        sink(sinkState, nullptr, milli);
        sink(sinkState, "", milli);
        sink(sinkState, "cf_bad", nullptr);
        return 3;
    }

    int __cdecl BodyHealth(void*, void*, Ck2NetModifierProviderSink sink, void* sinkState)
    {
        ++g_bodyCalls;
        if (sink == nullptr)
            return 0;
        int milli[CK2NET_MODIFIER_SOURCE_SLOTS] = {};
        milli[91] = 300;
        milli[156] = 50;
        sink(sinkState, "cf_health", milli);
        return 1;
    }

    int __cdecl BodyMany(void*, void*, Ck2NetModifierProviderSink sink, void* sinkState)
    {
        ++g_bodyCalls;
        if (sink == nullptr)
            return 0;
        int milli[CK2NET_MODIFIER_SOURCE_SLOTS] = {};
        milli[0] = 1;
        char name[32];
        for (int index = 0; index < CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS + 1; ++index)
        {
            std::snprintf(name, sizeof(name), "cf_many_%d", index);
            sink(sinkState, name, milli);
        }
        return CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS + 1;
    }

    int __cdecl BodyReentrant(void*, void*, Ck2NetModifierProviderSink sink, void* sinkState)
    {
        ++g_bodyCalls;
        if (sink == nullptr)
            return 0;
        int milli[CK2NET_MODIFIER_SOURCE_SLOTS] = {};
        milli[0] = 100;
        sink(sinkState, "cf_outer", milli);
        // A provider that triggers a recalculation again; the module must not recurse.
        Ck2NetModifierSource_Contribute(g_reenterCharacter);
        return 1;
    }
}

int RunModifierSourceFixtureCheck(void (*report)(const char* what, int ok))
{
    if (report == nullptr)
        return 1;
    int failures = 0;
    const auto check = [&](const char* what, bool ok) {
        report(what, ok ? 1 : 0);
        if (!ok)
            ++failures;
    };

    Ck2NetModifierProvider_Reset();

    // 1. The engine half and its refusals.
    Ck2NetModifierSourceEngine engine = {};
    engine.version = CK2NET_MODIFIER_SOURCE_API_VERSION + 1;
    engine.log = &FixtureLog;
    check("a wrong engine interface version is refused",
          Ck2NetModifierSource_Initialize(&engine) == CK2NET_MODIFIER_SOURCE_REFUSED);
    engine.version = CK2NET_MODIFIER_SOURCE_API_VERSION;
    check("a missing block callback is refused",
          Ck2NetModifierSource_Initialize(&engine) == CK2NET_MODIFIER_SOURCE_REFUSED);
    engine.allocateBlock = &FixtureAllocate;
    engine.constructBlock = &FixtureConstruct;
    engine.releaseBlock = &FixtureRelease;
    engine.pushSource = &FixturePush;
    check("the engine binds when every callback resolved",
          Ck2NetModifierSource_Initialize(&engine) == CK2NET_MODIFIER_SOURCE_BOUND);

    // 2. A character without a record runs nothing, not even a provider.
    {
        StandInCharacter recordless(nullptr);
        check("a character without a record pushes nothing",
              Ck2NetModifierSource_Contribute(&recordless) == 0 && g_bodyCalls == 0);
    }

    // 3. No provider: nothing is pushed.
    {
        StandInRecord record;
        StandInCharacter character(&record);
        check("no provider pushes nothing", Ck2NetModifierSource_Contribute(&character) == 0);
        check("no provider leaves the vector and total empty",
              record.Vector()->begin == record.Vector()->end && record.TotalSlots()[85] == 0);
    }

    // 4. One block per (character, name): duplicates merge, the total adds the slots, the
    //    fertility/health fields derive per touched field, pushed blocks stay for the engine.
    {
        Ck2NetModifierProvider_Reset();
        check("the first provider registers",
              Ck2NetModifierProvider_Register("moda", "a", &BodyAlphaBeta,
                                              reinterpret_cast<void*>(static_cast<uintptr_t>(0x40))) ==
                  CK2NET_MODIFIER_PROVIDER_REGISTERED);
        check("the duplicate-name provider registers",
              Ck2NetModifierProvider_Register("moda", "b", &BodyAlphaDuplicate, nullptr) ==
                  CK2NET_MODIFIER_PROVIDER_REGISTERED);
        check("the empty provider registers",
              Ck2NetModifierProvider_Register("modb", "c", &BodyEmpty, nullptr) ==
                  CK2NET_MODIFIER_PROVIDER_REGISTERED);
        check("the bad-entry provider registers",
              Ck2NetModifierProvider_Register("modb", "d", &BodyBad, nullptr) ==
                  CK2NET_MODIFIER_PROVIDER_REGISTERED);

        StandInRecord record;
        StandInCharacter character(&record);
        record.SetBase(500, 400);
        record.SetEffective(777, 888);
        g_bodyCalls = 0;
        g_bodyCharacter = nullptr;
        g_bodyState = nullptr;
        g_constructedNames.clear();
        g_releases = 0;
        g_allocations = 0;
        g_logs.clear();

        const int pushed = Ck2NetModifierSource_Contribute(&character);
        check("four providers answer two merged source blocks", pushed == 2);
        check("every provider body was called in order with the character and its state",
              g_bodyCalls == 4 && g_bodyCharacter == &character &&
                  g_bodyState == reinterpret_cast<void*>(static_cast<uintptr_t>(0x40)));
        check("one block was constructed per name plus none for the invalid entries",
              g_constructedNames.size() == 2 && g_constructedNames[0] == "cf_alpha" &&
                  g_constructedNames[1] == "cf_beta");
        check("the total's source vector holds exactly the two blocks",
              record.Vector()->end - record.Vector()->begin == 2);
        void* alpha = record.Vector()->begin[0];
        void* beta = record.Vector()->begin[1];
        check("the alpha block sums both contributions at slot 85",
              BlockSlot(alpha, 85) == 3000 && BlockSlot(alpha, 41) == 500 &&
                  BlockSlot(alpha, 42) == 250);
        check("the beta block carries its own slots",
              BlockSlot(beta, 90) == 200 && BlockSlot(beta, 155) == -100);
        check("the block's display name is the contribution name",
              std::strcmp(reinterpret_cast<const char*>(alpha) + 0x348, "cf_alpha") == 0 &&
                  std::strcmp(reinterpret_cast<const char*>(beta) + 0x348, "cf_beta") == 0);
        check("the pushed blocks clear has-value +0x391 and set collapse +0x390",
              static_cast<unsigned char*>(alpha)[0x391] == 0 &&
                  static_cast<unsigned char*>(beta)[0x391] == 0 &&
                  static_cast<unsigned char*>(alpha)[0x390] == 1 &&
                  static_cast<unsigned char*>(beta)[0x390] == 1);
        check("the total block adds the pushed slots",
              record.TotalSlots()[85] == 3000 && record.TotalSlots()[41] == 500 &&
                  record.TotalSlots()[42] == 250 && record.TotalSlots()[90] == 200 &&
                  record.TotalSlots()[155] == -100);
        check("effective fertility follows the total: 500 + 200 - 100",
              record.EffectiveFertility() == 600);
        check("effective health stays untouched when no health slot was contributed",
              record.EffectiveHealth() == 888);
        check("the module released no block the vector holds",
              g_releases == 0 && g_allocations == 2);
        check("the bad entries were skipped without a log",
              !FixtureLogged("refused") && !FixtureLogged("no block memory"));

        // The next recalculation: the engine's original resets the total and clears the vector
        // through vtable +0x58 (here EngineClear), then the hook contributes again.
        record.EngineClear();
        record.ResetTotal();
        record.SetEffective(777, 888);
        const int pushedAgain = Ck2NetModifierSource_Contribute(&character);
        check("a second recalculation pushes the two blocks again, not duplicates",
              pushedAgain == 2 && record.Vector()->end - record.Vector()->begin == 2 &&
                  g_constructedNames.size() == 4);
        check("the second recalculation's total matches the first",
              record.TotalSlots()[85] == 3000 && record.TotalSlots()[90] == 200 &&
                  record.TotalSlots()[155] == -100 && record.EffectiveFertility() == 600 &&
                  record.EffectiveHealth() == 888);
        check("the engine clear released the previous blocks, the module none of its own",
              g_releases == 2 && g_allocations == 4);
        record.EngineClear();
        check("every block was released exactly once",
              g_releases == g_allocations && record.Vector()->begin == record.Vector()->end);
    }

    // 5. A contribution that touches the health slots re-derives effective health from the
    //    total: base 400 + 300 + min(50, 0) = 700; fertility keeps its own value.
    {
        Ck2NetModifierProvider_Reset();
        Ck2NetModifierProvider_Register("modh", "a", &BodyHealth, nullptr);
        StandInRecord record;
        StandInCharacter character(&record);
        record.SetBase(500, 400);
        record.SetEffective(777, 888);
        g_allocations = 0;
        g_releases = 0;
        const int pushed = Ck2NetModifierSource_Contribute(&character);
        check("the health provider pushes one block", pushed == 1);
        check("effective health follows the total: 400 + 300 + min(50, 0)",
              record.EffectiveHealth() == 700 && record.TotalSlots()[91] == 300 &&
                  record.TotalSlots()[156] == 50);
        check("effective fertility stays untouched when no fertility slot was contributed",
              record.EffectiveFertility() == 777);
        record.EngineClear();
        check("the health block was released by the engine clear",
              g_releases == g_allocations && g_releases == 1);
    }

    // 6. A refused vector push releases the block and leaves the total alone (no leak, no line).
    {
        Ck2NetModifierProvider_Reset();
        Ck2NetModifierProvider_Register("moda", "a", &BodyAlphaBeta, nullptr);
        StandInRecord record;
        StandInCharacter character(&record);
        g_allocations = 0;
        g_releases = 0;
        g_logs.clear();
        g_refusePush = true;
        const int pushed = Ck2NetModifierSource_Contribute(&character);
        g_refusePush = false;
        check("a refused push answers no pushed block",
              pushed == 0 && record.Vector()->begin == record.Vector()->end);
        check("a refused push releases the block it could not hand over",
              g_allocations == 2 && g_releases == 2);
        check("a refused push leaves the total untouched", record.TotalSlots()[85] == 0);
        check("a refused push is one log line", FixtureLogged("source vector refused"));
    }

    // 7. A provider that re-enters the recalculation gets no second dispatch.
    {
        Ck2NetModifierProvider_Reset();
        Ck2NetModifierProvider_Register("modr", "a", &BodyReentrant, nullptr);
        StandInRecord record;
        StandInCharacter character(&record);
        g_reenterCharacter = &character;
        g_allocations = 0;
        g_releases = 0;
        g_logs.clear();
        g_bodyCalls = 0;
        const int pushed = Ck2NetModifierSource_Contribute(&character);
        check("the outer contribution is pushed once and the re-entrant pass is skipped",
              pushed == 1 && g_bodyCalls == 1 && record.TotalSlots()[0] == 100 &&
                  FixtureLogged("re-entered"));
        record.EngineClear();
        check("the re-entrant block is released by the engine clear", g_releases == g_allocations);
    }

    // 8. No provider after a reset pushes nothing.
    {
        Ck2NetModifierProvider_Reset();
        StandInRecord record;
        StandInCharacter character(&record);
        check("a reset registry pushes nothing",
              Ck2NetModifierSource_Contribute(&character) == 0);
    }

    // 9. The contribution cap bounds one pass and logs the overflow.
    {
        Ck2NetModifierProvider_Reset();
        Ck2NetModifierProvider_Register("modm", "a", &BodyMany, nullptr);
        StandInRecord record;
        StandInCharacter character(&record);
        g_allocations = 0;
        g_releases = 0;
        g_logs.clear();
        const int pushed = Ck2NetModifierSource_Contribute(&character);
        check("one pass keeps at most the contribution cap",
              pushed == CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS &&
                  record.Vector()->end - record.Vector()->begin ==
                      CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS);
        check("the overflow is one log line", FixtureLogged("contributions for one character"));
        check("the total carries every kept contribution",
              record.TotalSlots()[0] == CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS);
        record.EngineClear();
        check("every kept block is released by the engine clear",
              g_releases == g_allocations &&
                  g_releases == CK2NET_MODIFIER_SOURCE_MAX_CONTRIBUTIONS);
    }

    Ck2NetModifierProvider_Reset();
    check("no block was left allocated", g_allocations == g_releases);
    return failures;
}
}
