// Ck2NetModifierProviderFixture: see the header.

#include "ck2net_modifier_provider_fixture.h"

#include "ck2net_modifier_provider.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace ck2net
{
namespace
{
    struct Collected
    {
        std::string name;
        int milli[CK2NET_MODIFIER_PROVIDER_SLOTS] = {};
    };

    struct SinkState
    {
        std::vector<Collected> entries;
    };

    void __cdecl CollectSink(void* sinkState, const char* name, const int* milli)
    {
        auto* collected = static_cast<SinkState*>(sinkState);
        Collected entry;
        entry.name = name != nullptr ? name : "";
        if (milli != nullptr)
            std::memcpy(entry.milli, milli, sizeof(entry.milli));
        collected->entries.push_back(entry);
    }

    // A provider body that answers one named contribution with 2000 at slot 0 and 50 at the
    // last slot, and counts the character it was handed.
    int g_bodyCalls = 0;
    int __cdecl FirstBody(void* character, void* state, Ck2NetModifierProviderSink sink,
                          void* sinkState)
    {
        ++g_bodyCalls;
        if (character == nullptr || state == nullptr || sink == nullptr)
            return 0;
        int milli[CK2NET_MODIFIER_PROVIDER_SLOTS] = {};
        milli[0] = 2000;
        milli[CK2NET_MODIFIER_PROVIDER_SLOTS - 1] = 50;
        sink(sinkState, "cf_first_block", milli);
        return 1;
    }

    // A provider body that answers nothing: a character with no contribution.
    int __cdecl EmptyBody(void*, void*, Ck2NetModifierProviderSink, void*)
    {
        return 0;
    }
}

int RunModifierProviderFixtureCheck(void (*report)(const char* what, int ok))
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
    g_bodyCalls = 0;

    void* const character = reinterpret_cast<void*>(static_cast<uintptr_t>(0x2000));
    void* const firstState = reinterpret_cast<void*>(static_cast<uintptr_t>(0x40));
    void* const secondState = reinterpret_cast<void*>(static_cast<uintptr_t>(0x50));

    check("the registry starts empty", Ck2NetModifierProvider_Count() == 0);
    check("a null mod id is refused",
          Ck2NetModifierProvider_Register(nullptr, "catalog", &FirstBody, firstState) ==
              CK2NET_MODIFIER_PROVIDER_REFUSED);
    check("a null id is refused",
          Ck2NetModifierProvider_Register("mymod", nullptr, &FirstBody, firstState) ==
              CK2NET_MODIFIER_PROVIDER_REFUSED);
    check("an empty id is refused",
          Ck2NetModifierProvider_Register("mymod", "", &FirstBody, firstState) ==
              CK2NET_MODIFIER_PROVIDER_REFUSED);
    check("a null body is refused",
          Ck2NetModifierProvider_Register("mymod", "catalog", nullptr, firstState) ==
              CK2NET_MODIFIER_PROVIDER_REFUSED);
    check("nothing was recorded by the refusals", Ck2NetModifierProvider_Count() == 0);

    check("a provider registers",
          Ck2NetModifierProvider_Register("mymod", "catalog", &FirstBody, firstState) ==
              CK2NET_MODIFIER_PROVIDER_REGISTERED);
    check("the same mod and id again is a duplicate",
          Ck2NetModifierProvider_Register("mymod", "catalog", &EmptyBody, secondState) ==
              CK2NET_MODIFIER_PROVIDER_DUPLICATE);
    check("another mod may use the same id",
          Ck2NetModifierProvider_Register("othermod", "catalog", &EmptyBody, secondState) ==
              CK2NET_MODIFIER_PROVIDER_REGISTERED);
    check("two providers stand", Ck2NetModifierProvider_Count() == 2);

    const char* modId = nullptr;
    const char* id = nullptr;
    void* body = nullptr;
    void* state = nullptr;
    check("the first provider is listed with its pair and body state",
          Ck2NetModifierProvider_At(0, &modId, &id, &body, &state) == 1 &&
              modId != nullptr && std::strcmp(modId, "mymod") == 0 && id != nullptr &&
              std::strcmp(id, "catalog") == 0 && body == reinterpret_cast<void*>(&FirstBody) &&
              state == firstState);
    check("the second provider keeps its own mod and state",
          Ck2NetModifierProvider_At(1, &modId, &id, &body, &state) == 1 &&
              modId != nullptr && std::strcmp(modId, "othermod") == 0 &&
              body == reinterpret_cast<void*>(&EmptyBody) && state == secondState);
    check("an index outside the table writes nothing",
          Ck2NetModifierProvider_At(2, &modId, &id, &body, &state) == 0 &&
              Ck2NetModifierProvider_At(-1, &modId, &id, &body, &state) == 0);

    // The way the recalculation consumes providers: enumerate, then call each body with a
    // sink of its own.
    SinkState sink;
    int delivered = 0;
    for (int index = 0; index < Ck2NetModifierProvider_Count(); ++index)
    {
        if (Ck2NetModifierProvider_At(index, nullptr, nullptr, &body, &state) == 0)
            continue;
        const auto call = reinterpret_cast<Ck2NetModifierProviderBody>(body);
        delivered += call(character, state, &CollectSink, &sink);
    }
    check("calling every provider delivers the one contribution of the first",
          delivered == 1 && sink.entries.size() == 1 && g_bodyCalls == 1);
    check("the contribution carries the modifier name",
          sink.entries.size() == 1 && sink.entries[0].name == "cf_first_block");
    check("the contribution carries the block's slots in slot order",
          sink.entries.size() == 1 && sink.entries[0].milli[0] == 2000 &&
              sink.entries[0].milli[1] == 0 &&
              sink.entries[0].milli[CK2NET_MODIFIER_PROVIDER_SLOTS - 1] == 50);

    for (int index = 2; index < CK2NET_MODIFIER_PROVIDER_MAX + 2; ++index)
    {
        char name[32];
        std::snprintf(name, sizeof(name), "filler_%d", index);
        if (Ck2NetModifierProvider_Register("fillermod", name, &EmptyBody, secondState) !=
            CK2NET_MODIFIER_PROVIDER_REGISTERED)
            break;
    }
    check("the table fills to its cap", Ck2NetModifierProvider_Count() == CK2NET_MODIFIER_PROVIDER_MAX);
    check("a provider past the cap is refused",
          Ck2NetModifierProvider_Register("fillermod", "overflow", &EmptyBody, secondState) ==
              CK2NET_MODIFIER_PROVIDER_FULL);

    Ck2NetModifierProvider_Reset();
    check("the reset drops every provider", Ck2NetModifierProvider_Count() == 0);

    return failures;
}
}
