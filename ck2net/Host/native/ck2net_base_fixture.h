// The base-member fixture: rows with real offsets and real CK2AL witnesses, proving the
// descriptor interpreter before the generated table is asked anything. Only
// RunBaseFixtureCheck binds it.

#ifndef CK2NET_BASE_FIXTURE_H
#define CK2NET_BASE_FIXTURE_H

#include "ck2net_base.h"

namespace ck2net
{
    enum BaseFixtureEntity : std::uint32_t
    {
        kFixtureEntityCharacter = 0,
        kFixtureEntityTitle = 1,
    };

    enum BaseFixtureMember : std::uint32_t
    {
        kFixtureAge = 0,
        kFixturePrestige = 1,
        kFixtureWithheld = 2,
        kFixtureRefusedStore = 3,
        kFixtureTitleOrdinal = 4,
        kFixtureCallGetter = 5,
        kFixtureCallSetter = 6,
        kFixtureStepCall = 7,
        kFixtureMask = 8,
        kFixtureDateYear = 9,
        kFixtureEffectDelta = 10,
        kFixtureEffectBool = 11,
        kFixtureMemberCount = 12,
    };

    constexpr int kBaseFixtureCount = kFixtureMemberCount;

    static_assert(BaseRowsFit(kFixtureMemberCount), "the fixture table fits the bind's storage");

    constexpr std::uint32_t kFixtureAgeWitness = 19872;       // 0x140B1C040, the age body
    constexpr std::uint32_t kFixturePrestigeWitness = 19740;  // 0x140B0F8A0, prestige
    constexpr std::uint32_t kFixtureMissingWitness = 999999;

    // Stand-in ids: FixtureResolve maps them to local functions, so no engine body is called.
    constexpr std::uint32_t kFixtureGetCallId = 9001;
    constexpr std::uint32_t kFixtureSetCallId = 9002;
    constexpr std::uint32_t kFixtureStepCallId = 9003;

    constexpr BaseRow kBaseFixtureRows[kFixtureMemberCount] = {
        {"Fixture.CharacterAge",
         kFixtureEntityCharacter, kFixtureAge, kFixtureAgeWitness, kFixtureAgeWitness, 0, 0,
         kBaseOpRaw, kBaseOpRaw, kBaseRefuseNone, kBaseSetVoid, kBaseTypeU16, 2,
         {},
         {{kBaseStepAdd, 0x1ca, 0}, {kBaseStepLoad, kBaseTypeU16, 0}}},

        {"Fixture.CharacterPrestige",
         kFixtureEntityCharacter, kFixturePrestige, kFixturePrestigeWitness,
         kFixturePrestigeWitness, 0, 0, kBaseOpRaw, kBaseOpRaw, kBaseRefuseNone, kBaseSetVoid,
         kBaseTypeI32, 4,
         {},
         {{kBaseStepAdd, 0x28, 0},
          {kBaseStepDeref, 0, 0},
          {kBaseStepAdd, 0x1a4, 0},
          {kBaseStepLoad, kBaseTypeI32, 0}}},

        {"Fixture.CharacterWithheld",
         kFixtureEntityCharacter, kFixtureWithheld, kFixtureMissingWitness,
         kFixtureMissingWitness, 0, 0, kBaseOpRaw, kBaseOpRaw, kBaseRefuseNone, kBaseSetVoid,
         kBaseTypeU8, 2,
         {},
         {{kBaseStepAdd, 0x1d0, 0}, {kBaseStepLoad, kBaseTypeU8, 0}}},

        {"Fixture.CharacterRefusedStore",
         kFixtureEntityCharacter, kFixtureRefusedStore, kFixtureAgeWitness, 0, 0, 0,
         kBaseOpRaw, kBaseOpRefuse, kBaseRefuseWriteNone, kBaseSetVoid, kBaseTypeI32, 2,
         {},
         {{kBaseStepAdd, 0x1d4, 0}, {kBaseStepLoad, kBaseTypeI32, 0}}},

        {"Fixture.TitleOrdinal",
         kFixtureEntityTitle, 0, kFixtureAgeWitness, kFixtureAgeWitness, 0, 0,
         kBaseOpRaw, kBaseOpRaw, kBaseRefuseNone, kBaseSetVoid, kBaseTypeI32, 2,
         {},
         {{kBaseStepAdd, 0x3f0, 0}, {kBaseStepLoad, kBaseTypeI32, 0}}},

        {"Fixture.CharacterCallGetter",
         kFixtureEntityCharacter, kFixtureCallGetter, kFixtureAgeWitness, 0, kFixtureGetCallId,
         0, kBaseOpCall, kBaseOpRefuse, kBaseRefuseWriteNone, kBaseSetVoid, kBaseTypeI64, 0,
         {},
         {}},

        {"Fixture.CharacterCallSetter",
         kFixtureEntityCharacter, kFixtureCallSetter, kFixtureAgeWitness, kFixtureAgeWitness, 0,
         kFixtureSetCallId, kBaseOpRaw, kBaseOpCall, kBaseRefuseNone, kBaseSetI32,
         kBaseTypeI32, 2,
         {},
         {{kBaseStepAdd, 0x1b8, 0}, {kBaseStepLoad, kBaseTypeI32, 0}}},

        {"Fixture.CharacterStepCall",
         kFixtureEntityCharacter, kFixtureStepCall, kFixtureAgeWitness, 0, 0, 0, kBaseOpRaw,
         kBaseOpRefuse, kBaseRefuseWriteNone, kBaseSetVoid, kBaseTypeI32, 3,
         {},
         {{kBaseStepCall, 0, kFixtureStepCallId},
          {kBaseStepAdd, 0x10, 0},
          {kBaseStepLoad, kBaseTypeI32, 0}}},

        {"Fixture.CharacterMask",
         kFixtureEntityCharacter, kFixtureMask, kFixtureAgeWitness, 0, 0, 0, kBaseOpRaw,
         kBaseOpRefuse, kBaseRefuseWriteNone, kBaseSetVoid, kBaseTypeU8, 3,
         {},
         {{kBaseStepAdd, 0x1c6, 0},
          {kBaseStepLoad, kBaseTypeU8, 0},
          {kBaseStepMask, 0x0f, 0}}},

        {"Fixture.CharacterBirthYear",
         kFixtureEntityCharacter, kFixtureDateYear, kFixtureAgeWitness, 0, 0, 0, kBaseOpRaw,
         kBaseOpRefuse, kBaseRefuseWriteNone, kBaseSetVoid, kBaseTypeI32, 3,
         {},
         {{kBaseStepAdd, 0xb8, 0},
          {kBaseStepLoad, kBaseTypeI32, 0},
          {kBaseStepDateYear, 0, 0}}},

        // The effect rows: no proved writer, but the key has an effect arm.
        // The fixture executor clamps the numeric form (0x140591130#L71-L78).
        {"Fixture.CharacterEffectDelta",
         kFixtureEntityCharacter, kFixtureEffectDelta, kFixtureAgeWitness, 0, 0, 0,
         kBaseOpRaw, kBaseOpEffect, kBaseRefuseNone, kBaseSetVoid, kBaseTypeI32, 2,
         {},
         {{kBaseStepAdd, 0x1d8, 0}, {kBaseStepLoad, kBaseTypeI32, 0}},
         "fixture_piety", kBaseEffectDelta},

        {"Fixture.CharacterEffectBool",
         kFixtureEntityCharacter, kFixtureEffectBool, kFixtureAgeWitness, 0, 0, 0,
         kBaseOpRaw, kBaseOpEffect, kBaseRefuseNone, kBaseSetVoid, kBaseTypeU8, 2,
         {},
         {{kBaseStepAdd, 0x1dc, 0}, {kBaseStepLoad, kBaseTypeU8, 0}},
         "fixture_flag", kBaseEffectBool},
    };

    using BaseCheckReport = void (*)(const char* what, int ok);
    int RunBaseFixtureCheck(BaseCheckReport report);
}

#endif
