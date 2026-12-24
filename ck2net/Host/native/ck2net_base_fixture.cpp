// The fixture proof for the base-member interpreter: no game, no CK2AL.

#include "ck2net_base_fixture.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace
{
    int g_logLines = 0;
    int g_withheldLines = 0;
    int g_refuseLines = 0;
    int g_lastLevel = -1;
    char g_lastText[256] = {};

    void* g_getCallObject = nullptr;
    int g_getCallCalls = 0;
    void* g_setCallObject = nullptr;
    std::int32_t g_setCallValue = 0;
    int g_setCallCalls = 0;
    void* g_stepCallObject = nullptr;

    void* g_effectObject = nullptr;
    int g_effectCalls = 0;
    int g_effectKind = -1;
    std::int64_t g_effectAmount = 0;
    char g_effectScript[64] = {};

    int __cdecl FixtureEffect(void* /*user*/, void* object, const char* script, int kind,
                              std::int64_t amount)
    {
        ++g_effectCalls;
        g_effectObject = object;
        g_effectKind = kind;
        g_effectAmount = amount;
        std::snprintf(g_effectScript, sizeof(g_effectScript), "%s", script != nullptr ? script : "");
        if (object == nullptr)
            return 0;
        if (std::strcmp(g_effectScript, "fixture_piety") == 0)
        {
            std::int32_t current = 0;
            std::memcpy(&current, static_cast<unsigned char*>(object) + 0x1d8, sizeof(current));
            std::int64_t next = static_cast<std::int64_t>(current) + amount;
            if (next < 0)
                next = 0;
            if (next > 100)
                next = 100;
            const std::int32_t stored = static_cast<std::int32_t>(next);
            std::memcpy(static_cast<unsigned char*>(object) + 0x1d8, &stored, sizeof(stored));
            return 1;
        }
        if (std::strcmp(g_effectScript, "fixture_flag") == 0)
        {
            const std::uint8_t stored = amount != 0 ? 1 : 0;
            std::memcpy(static_cast<unsigned char*>(object) + 0x1dc, &stored, sizeof(stored));
            return 1;
        }
        return 0;
    }

    void __cdecl FixtureLog(int level, const char* text, void* /*user*/)
    {
        ++g_logLines;
        g_lastLevel = level;
        std::snprintf(g_lastText, sizeof(g_lastText), "%s", text);
        const std::string line(text != nullptr ? text : "");
        if (line.find("Fixture.CharacterWithheld") != std::string::npos)
            ++g_withheldLines;
        if (line.find("write-none") != std::string::npos)
            ++g_refuseLines;
    }

    std::int64_t __cdecl FixtureGetCall(void* object)
    {
        g_getCallObject = object;
        ++g_getCallCalls;
        return 0x1234;
    }

    void __cdecl FixtureSetCall(void* object, std::int32_t value)
    {
        g_setCallObject = object;
        g_setCallValue = value;
        ++g_setCallCalls;
        if (object != nullptr)
            std::memcpy(static_cast<unsigned char*>(object) + 0x1c4, &value, sizeof(value));
    }

    void* __cdecl FixtureStepCall(void* object)
    {
        g_stepCallObject = object;
        return static_cast<unsigned char*>(object) + 0x300;
    }

    bool __cdecl FixtureResolve(std::uint32_t id, void* /*user*/, std::uintptr_t* outAddress)
    {
        *outAddress = 0;
        switch (id)
        {
            case ck2net::kFixtureAgeWitness: *outAddress = 0x1000; return true;
            case ck2net::kFixturePrestigeWitness: *outAddress = 0x2000; return true;
            case ck2net::kFixtureGetCallId:
                *outAddress = reinterpret_cast<std::uintptr_t>(&FixtureGetCall);
                return true;
            case ck2net::kFixtureSetCallId:
                *outAddress = reinterpret_cast<std::uintptr_t>(&FixtureSetCall);
                return true;
            case ck2net::kFixtureStepCallId:
                *outAddress = reinterpret_cast<std::uintptr_t>(&FixtureStepCall);
                return true;
            default: return false;
        }
    }

    template <typename T>
    void Place(unsigned char* base, std::size_t offset, T value)
    {
        std::memcpy(base + offset, &value, sizeof(value));
    }

    struct Fixture
    {
        alignas(16) unsigned char object[0x400] = {};
        alignas(16) unsigned char record[0x200] = {};

        void Fill()
        {
            std::memset(object, 0, sizeof(object));
            std::memset(record, 0, sizeof(record));
            Place(object, 0x1ca, static_cast<std::uint16_t>(42));
            Place(object, 0x28, static_cast<void*>(record));
            Place(record, 0x1a4, static_cast<std::int32_t>(1500));
            Place(object, 0x1d4, static_cast<std::int32_t>(7));
            Place(object, 0x3f0, static_cast<std::int32_t>(5));
            Place(object, 0x1d8, static_cast<std::int32_t>(30));
            Place(object, 0x1dc, static_cast<std::uint8_t>(0));
            Place(object, 0x1b8, static_cast<std::int32_t>(321));
            Place(object, 0x1c6, static_cast<std::uint8_t>(0xb7));
            Place(object, 0x310, static_cast<std::int32_t>(0x77));
            Place(object, 0xb8, static_cast<std::int32_t>(51342360));
        }
    };
}

namespace ck2net
{
    int RunBaseFixtureCheck(BaseCheckReport report)
    {
        int failures = 0;
        auto check = [&](const char* what, bool ok)
        {
            if (!ok)
                ++failures;
            if (report != nullptr)
                report(what, ok ? 1 : 0);
        };

        g_logLines = 0;
        g_withheldLines = 0;
        g_refuseLines = 0;
        g_getCallObject = nullptr;
        g_getCallCalls = 0;
        g_setCallObject = nullptr;
        g_setCallValue = 0;
        g_setCallCalls = 0;
        g_stepCallObject = nullptr;
        BaseCallbacks callbacks{};
        callbacks.resolve = &FixtureResolve;
        callbacks.log = &FixtureLog;
        callbacks.user = nullptr;
        callbacks.effect = &FixtureEffect;

        const int wired = BaseBind(kBaseFixtureRows, kFixtureMemberCount, callbacks);
        check("the bind wires 11 of 12 fixture rows", wired == 11 && BaseWiredCount() == 11);
        check("the bind logged the refusal once", g_logLines == 1);
        check("the bind reports the withheld member once",
              g_withheldLines == 1 && g_lastLevel == 2 &&
              std::string(g_lastText).find("999999") != std::string::npos);
        check("the refused row is the withheld one",
              !BaseRowIsWired(kFixtureWithheld) && BaseRowIsWired(kFixtureAge) &&
              BaseRowIsWired(kFixturePrestige) && BaseRowIsWired(kFixtureRefusedStore) &&
              BaseRowIsWired(kFixtureTitleOrdinal));

        Fixture fixture;
        fixture.Fill();
        std::int64_t value = -1;

        check("BaseRead reads the u16 at character + 0x1ca",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness,
                       &value) == 1 &&
              value == 42);
        check("BaseRead walks the two-step path through + 0x28 to + 0x1a4",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixturePrestige,
                       kFixturePrestigeWitness, &value) == 1 &&
              value == 1500);
        check("BaseRead reads the title row when its entity is named",
              BaseRead(fixture.object, kFixtureEntityTitle, kFixtureTitleOrdinal,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 5);
        check("the entity mismatch refuses (-1)",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureTitleOrdinal,
                       kFixtureAgeWitness, &value) == -1);
        check("the witness mismatch refuses (-1)",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureAge, 1234, &value) == -1);

        value = 99;
        const int withheld = BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureWithheld,
                                      kFixtureMissingWitness, &value);
        check("the withheld member answers -1 and leaves the scalar cleared",
              withheld == -1 && value == 0);
        check("the withheld member did not log again on the call", g_withheldLines == 1);
        BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureWithheld,
                 kFixtureMissingWitness, &value);
        check("a second call is still one line", g_withheldLines == 1);
        check("the wired neighbours still answer",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness,
                       &value) == 1 &&
              value == 42);

        check("BaseWrite stores the row's width at + 0x1ca",
              BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness,
                        55) == 1 &&
              *reinterpret_cast<std::uint16_t*>(fixture.object + 0x1ca) == 55);
        check("the store did not move the neighbouring bytes",
              *reinterpret_cast<std::uint16_t*>(fixture.object + 0x1c8) == 0);
        check("the stored value reads back",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness,
                       &value) == 1 &&
              value == 55);
        check("BaseWrite truncates to the row's type",
              BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness,
                        0x10002) == 1 &&
              *reinterpret_cast<std::uint16_t*>(fixture.object + 0x1ca) == 2);

        const int refused = BaseWrite(fixture.object, kFixtureEntityCharacter,
                                      kFixtureRefusedStore, 0, 9);
        check("the write-none row refuses (-1) and does not store",
              refused == -1 && *reinterpret_cast<std::int32_t*>(fixture.object + 0x1d4) == 7);
        check("the refusal is one line with the reason", g_refuseLines == 1);
        BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureRefusedStore, 0, 9);
        check("a second refused write is still one line", g_refuseLines == 1);
        check("the refusing row's getter still reads",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureRefusedStore,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 7);

        check("the four op-shape rows wired",
              BaseRowIsWired(kFixtureCallGetter) && BaseRowIsWired(kFixtureCallSetter) &&
              BaseRowIsWired(kFixtureStepCall) && BaseRowIsWired(kFixtureMask));

        value = -1;
        check("a get=call row answers the stand-in's exact value",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureCallGetter,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 0x1234 && g_getCallCalls == 1 && g_getCallObject == fixture.object);

        check("a call: path step hops through the stand-in",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureStepCall,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 0x77 && g_stepCallObject == fixture.object);

        check("a mask row answers the masked value",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureMask,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 0x07 &&
              *reinterpret_cast<const std::uint8_t*>(fixture.object + 0x1c6) == 0xb7);

        check("a date-year row answers the year, not the packed word",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureDateYear,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 861 &&
              *reinterpret_cast<const std::int32_t*>(fixture.object + 0xb8) == 51342360);

        g_effectCalls = 0;
        g_effectObject = nullptr;
        g_effectKind = -1;
        g_effectAmount = 0;
        check("an effect setter executes its key with the delta the caller computed",
              BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureEffectDelta, 0,
                        10) == 1 &&
              g_effectCalls == 1 && g_effectObject == fixture.object &&
              g_effectKind == kBaseEffectDelta && g_effectAmount == 10 &&
              std::strcmp(g_effectScript, "fixture_piety") == 0 &&
              *reinterpret_cast<const std::int32_t*>(fixture.object + 0x1d8) == 40);
        check("the effect arm's clamp is the value the getter now reads",
              BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureEffectDelta, 0,
                        100) == 1 &&
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureEffectDelta,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 100);
        check("a yes-no key carries the script word, not a delta",
              BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureEffectBool, 0,
                        1) == 1 &&
              g_effectKind == kBaseEffectBool && g_effectAmount == 1 &&
              *reinterpret_cast<const std::uint8_t*>(fixture.object + 0x1dc) == 1);
        check("the yes-no form clears too",
              BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureEffectBool, 0,
                        0) == 1 &&
              *reinterpret_cast<const std::uint8_t*>(fixture.object + 0x1dc) == 0);

        {
            BaseCallbacks noEffect = callbacks;
            noEffect.effect = nullptr;
            g_logLines = 0;
            g_lastLevel = -1;
            g_lastText[0] = '\0';
            BaseBind(kBaseFixtureRows, kFixtureMemberCount, noEffect);
            const int before = *reinterpret_cast<const std::int32_t*>(fixture.object + 0x1d8);
            const int refusedEffect = BaseWrite(fixture.object, kFixtureEntityCharacter,
                                                kFixtureEffectDelta, 0, 5);
            check("an effect row with no executor refuses (-1) and stores nothing",
                  refusedEffect == -1 &&
                  *reinterpret_cast<const std::int32_t*>(fixture.object + 0x1d8) == before);
            check("the missing executor is one line that names it",
                  g_logLines == 2 && g_lastLevel == 2 &&
                  std::string(g_lastText).find("no effect executor") != std::string::npos);
            BaseBind(kBaseFixtureRows, kFixtureMemberCount, callbacks);
        }

        check("the set=call row's getter reads its own path",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixtureCallSetter,
                       kFixtureAgeWitness, &value) == 1 &&
              value == 321);

        check("a set=call row hands the mutator the object, not the field address",
              BaseWrite(fixture.object, kFixtureEntityCharacter, kFixtureCallSetter,
                        kFixtureAgeWitness, -7) == 1 &&
              g_setCallCalls == 1 && g_setCallObject == fixture.object &&
              g_setCallValue == -7 &&
              *reinterpret_cast<const std::int32_t*>(fixture.object + 0x1c4) == -7);

        check("a null object is the empty answer (0)",
              BaseRead(nullptr, kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness,
                       &value) == 0 && value == 0);
        Place(fixture.object, 0x28, static_cast<void*>(nullptr));
        check("a null record after the deref is 0, not a fault",
              BaseRead(fixture.object, kFixtureEntityCharacter, kFixturePrestige,
                       kFixturePrestigeWitness, &value) == 0 &&
              value == 0);
        fixture.Fill();

        check("an unreadable object answers -2",
              BaseRead(reinterpret_cast<void*>(static_cast<std::uintptr_t>(16)),
                       kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness, &value) == -2);

        g_logLines = 0;
        g_lastLevel = -1;
        g_lastText[0] = '\0';
        const int empty = BaseBind(nullptr, 0, callbacks);
        check("an empty bind wires nothing",
              empty == 0 && BaseWiredCount() == 0 && BaseRowCount() == 0);
        check("the empty table is one line that names the wiring failure",
              g_logLines == 1 && g_lastLevel == 2 &&
              std::string(g_lastText).find("wiring failure") != std::string::npos &&
              std::string(g_lastText).find("Fixture.") == std::string::npos);

        static constexpr BaseRow kMalformed[] = {
            {"Fixture.MalformedNoPath", kFixtureEntityCharacter, 0, kFixtureAgeWitness,
             kFixtureAgeWitness, 0, 0, kBaseOpRaw, kBaseOpRaw, kBaseRefuseNone, kBaseSetVoid,
             kBaseTypeI32, 0, {}, {}},
            {"Fixture.MalformedNoLoad", kFixtureEntityCharacter, 1, kFixtureAgeWitness,
             kFixtureAgeWitness, 0, 0, kBaseOpRaw, kBaseOpRaw, kBaseRefuseNone, kBaseSetVoid,
             kBaseTypeI32, 2, {}, {{kBaseStepAdd, 0x1c8, 0}, {kBaseStepAdd, 4, 0}}},
            {"Fixture.MalformedSetSig", kFixtureEntityCharacter, 2, kFixtureAgeWitness,
             kFixtureAgeWitness, 0, kFixtureSetCallId, kBaseOpRaw, kBaseOpCall, kBaseRefuseNone,
             9, kBaseTypeI32, 2, {},
             {{kBaseStepAdd, 0x1c8, 0}, {kBaseStepLoad, kBaseTypeI32, 0}}},
            {"Fixture.MalformedStepKind", kFixtureEntityCharacter, 3, kFixtureAgeWitness,
             kFixtureAgeWitness, 0, 0, kBaseOpRaw, kBaseOpRaw, kBaseRefuseNone, kBaseSetVoid,
             kBaseTypeI32, 2, {}, {{9, 0, 0}, {kBaseStepLoad, kBaseTypeI32, 0}}},
        };
        g_logLines = 0;
        const int malformed = BaseBind(kMalformed, 4, callbacks);
        check("every malformed row is refused at bind",
              malformed == 0 && BaseRowCount() == 4 && BaseWiredCount() == 0);
        check("the malformed refusals are one line each", g_logLines == 4 && g_lastLevel == 2);
        bool allRefused = true;
        for (int index = 0; index < 4; ++index)
            allRefused = allRefused && !BaseRowIsWired(index);
        check("no malformed row is marked wired", allRefused);
        value = 99;
        check("a raw row with no path answers -1, not the object base",
              BaseRead(fixture.object, kFixtureEntityCharacter, 0, kFixtureAgeWitness, &value) ==
                  -1 &&
              value == 0);
        check("a path with no terminal load answers -1",
              BaseRead(fixture.object, kFixtureEntityCharacter, 1, kFixtureAgeWitness, &value) ==
                  -1);
        check("an unknown set signature kind answers -1",
              BaseWrite(fixture.object, kFixtureEntityCharacter, 2, kFixtureAgeWitness, 3) == -1);
        check("an unknown step kind answers -1",
              BaseRead(fixture.object, kFixtureEntityCharacter, 3, kFixtureAgeWitness, &value) ==
                  -1);

        BaseBind(kBaseFixtureRows, kFixtureMemberCount, callbacks);
        return failures;
    }
}
