using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal static unsafe partial class ScopeSelfTest
{
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetMartial(nint pointer) => pointer == MePointer ? 9 : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetDiplomacy(nint pointer) => pointer == MePointer ? 14 : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetStewardship(nint pointer) => pointer == MePointer ? 6 : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetIntrigue(nint pointer) => pointer == MePointer ? 4 : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetTier(nint pointer) => pointer == MePointer ? 3 : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasLaw(nint pointer, nint name) =>
        pointer == MePointer && KeyEquals(name, "crown_authority_2") ? (byte)1 : (byte)0;

    private static readonly List<string> FlagCalls = new();

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasTrait(nint pointer, nint name) =>
        pointer == MePointer && KeyEquals(name, "brave") ? (byte)1 : (byte)0;

    private const nint BraveTraitObject = 0x7000;

    private static int TraitNamedCalls;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInTraitNamed(nint name, int* outId, nint* outObject)
    {
        TraitNamedCalls += 1;
        if (outId != null)
            *outId = -1;
        if (outObject != null)
            *outObject = 0;
        if (!KeyEquals(name, "brave"))
            return 0;
        if (outId != null)
            *outId = 7;
        if (outObject != null)
            *outObject = BraveTraitObject;
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasTraitId(nint pointer, int id) =>
        pointer == MePointer && (id == 7 || id == 12) ? (byte)1 : (byte)0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInReligionId(nint objectPointer) =>
        objectPointer == CatholicPointer ? 4 : -1;

    private static readonly int[] TraitIds = { 7, 12 };

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInTraitSet(nint pointer, int index, int* outId)
    {
        if (pointer != MePointer)
            return 0;
        if (index >= 0 && index < TraitIds.Length && outId != null)
            *outId = TraitIds[index];
        return TraitIds.Length;
    }

    private static readonly List<string> RemovedTraits = new();

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInRemoveTrait(nint pointer, nint name) =>
        RemovedTraits.Add(Text(name));

    private static readonly Dictionary<string, (nint Object, int Id)> StandInReligions = new()
    {
        ["catholic"] = (CatholicPointer, 4),
        ["sunni"] = (SunniPointer, 8),
        ["groupless_faith"] = (GrouplessFaithPointer, 9),
    };

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInReligionOf(nint character, int kind, int* outId, nint* outObject,
        nint* outGroup)
    {
        if (outId != null) *outId = -1;
        if (outObject != null) *outObject = 0;
        if (outGroup != null) *outGroup = 0;
        if (kind < 0 || kind > 2)
            return 0;
        if (character == PublicOnlyPointer)
        {
            if (kind == 1)
                return 0;
            if (outId != null) *outId = 4;
            if (outObject != null) *outObject = CatholicPointer;
            if (outGroup != null) *outGroup = ChristianGroupPointer;
            return 1;
        }
        if (character == NoGroupPointer)
        {
            if (kind == 0)
            {
                if (outId != null) *outId = 4;
                if (outObject != null) *outObject = CatholicPointer;
                if (outGroup != null) *outGroup = ChristianGroupPointer;
                return 1;
            }
            if (outId != null) *outId = 9;
            if (outObject != null) *outObject = GrouplessFaithPointer;
            return 1; // outGroup stays 0
        }
        if (character == SunniCharacterPointer)
        {
            if (kind != 0)
                return 0;
            if (outId != null) *outId = 8;
            if (outObject != null) *outObject = SunniPointer;
            if (outGroup != null) *outGroup = MuslimGroupPointer;
            return 1;
        }
        if (character != MePointer && character != GrandLiegePointer)
            return 0;

        (nint religion, int id, nint group) = kind switch
        {
            0 when character == MePointer => (_meReligionPointer, _meReligionId, _meReligionGroup),
            0 => (CatholicPointer, 4, ChristianGroupPointer),
            1 => (SunniPointer, 8, MuslimGroupPointer),
            _ => (SunniPointer, 8, MuslimGroupPointer),
        };
        if (outId != null) *outId = id;
        if (outObject != null) *outObject = religion;
        if (outGroup != null) *outGroup = group;
        return 1;
    }

    // The public faith SetReligion writes for `me`: the read-back through ReligionOf proves the write.
    private static nint _meReligionPointer = CatholicPointer;
    private static int _meReligionId = 4;
    private static nint _meReligionGroup = ChristianGroupPointer;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInReligionName(nint objectPointer, int nameKind, byte* buffer,
        int capacity)
    {
        string? name = (objectPointer, nameKind) switch
        {
            (CatholicPointer, 0) => "catholic",
            (SunniPointer, 0) => "sunni",
            (GrouplessFaithPointer, 0) => "groupless_faith",
            (ChristianGroupPointer, 1) => "christian",
            (MuslimGroupPointer, 1) => "muslim",
            (NorthGermanicGroupPointer, 2) => "north_germanic",
            (NorthGermanicGroupPointer2, 2) => "north_germanic",
            (LatinGroupPointer, 2) => "latin",
            _ => null,
        };
        if (name == null || buffer == null || capacity <= 0)
            return -1;
        int written = Math.Min(name.Length, capacity - 1);
        for (int index = 0; index < written; ++index)
            buffer[index] = (byte)name[index];
        buffer[written] = 0;
        return written;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInReligionNamed(nint name, int nameKind, nint* outObject)
    {
        if (outObject != null) *outObject = 0;
        string key = Text(name);
        if (nameKind == 2)
        {
            nint group = key switch
            {
                "north_germanic" => NorthGermanicGroupPointer,
                "latin" => LatinGroupPointer,
                _ => 0,
            };
            if (group == 0 || outObject == null)
                return 0;
            *outObject = group;
            return 1;
        }
        if (nameKind == 1)
        {
            nint group = key switch
            {
                "christian" => ChristianGroupPointer,
                "muslim" => MuslimGroupPointer,
                _ => 0,
            };
            if (group == 0 || outObject == null)
                return 0;
            *outObject = group;
            return 1;
        }
        if (!StandInReligions.TryGetValue(key, out (nint Object, int Id) found) ||
            outObject == null)
            return 0;
        *outObject = found.Object;
        return 1;
    }

    private static readonly Dictionary<nint, string> StandInCultures = new()
    {
        [unchecked((nint)CultureA)] = "greek",
        [unchecked((nint)CultureB)] = "norse",
        // The culture that carries the same-name twin group.
        [unchecked((nint)CultureC)] = "gothic",
    };

    private static long _meCulture = CultureA;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInProvinceCulture(int provinceId, nint* outObject)
    {
        if (outObject != null)
            *outObject = 0;
        if (provinceId != (int)ProvincePointer || outObject == null)
            return 0;
        *outObject = unchecked((nint)CultureA);
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInProvinceReligion(int provinceId, int* outId, nint* outObject, nint* outGroup)
    {
        if (outId != null) *outId = -1;
        if (outObject != null) *outObject = 0;
        if (outGroup != null) *outGroup = 0;
        if (provinceId != (int)ProvincePointer || outObject == null)
            return 0;
        if (outId != null) *outId = 4;
        *outObject = CatholicPointer;
        if (outGroup != null) *outGroup = ChristianGroupPointer;
        return 1;
    }

    private static int _abdicateCalls;
    private static byte _abdicateValue;
    private static int _banishCalls;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInAbdicate(nint character, byte value)
    {
        ++_abdicateCalls;
        _abdicateValue = value;
        return character == MePointer ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInBanish(nint character)
    {
        ++_banishCalls;
        return character == MePointer ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetCulture(nint character, nint culture)
    {
        if (character != MePointer || culture == 0)
            return 0;
        _meCulture = (long)culture;
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInSetReligion(nint character, nint religion)
    {
        if (character != MePointer || religion == 0)
            return 0;
        if (religion == SunniPointer)
        {
            _meReligionPointer = SunniPointer;
            _meReligionId = 8;
            _meReligionGroup = MuslimGroupPointer;
            return 1;
        }
        if (religion == CatholicPointer)
        {
            _meReligionPointer = CatholicPointer;
            _meReligionId = 4;
            _meReligionGroup = ChristianGroupPointer;
            return 1;
        }
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInCultureOf(nint character, nint* outObject)
    {
        if (outObject != null)
            *outObject = 0;
        long culture = character switch
        {
            MePointer => _meCulture,
            LiegePointer => CultureA,
            GrandLiegePointer => CultureB,
            SameNameGroupPointer => CultureC,
            NoCulturePointer or NoCulturePointer2 => NoCultureObject,
            _ => 0,
        };
        if (culture == 0 || outObject == null)
            return 0;
        if (culture == NoCultureObject)
            return 0;
        *outObject = unchecked((nint)culture);
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInCultureName(nint objectPointer, byte* buffer, int capacity)
    {
        if (buffer == null || capacity <= 0 ||
            !StandInCultures.TryGetValue(objectPointer, out string? name))
            return -1;
        int written = Math.Min(name.Length, capacity - 1);
        for (int index = 0; index < written; ++index)
            buffer[index] = (byte)name[index];
        buffer[written] = 0;
        return written;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInCultureNamed(nint name, nint* outObject)
    {
        if (outObject != null)
            *outObject = 0;
        string key = Text(name);
        foreach (KeyValuePair<nint, string> entry in StandInCultures)
        {
            if (entry.Value != key)
                continue;
            if (outObject != null)
                *outObject = entry.Key;
            return 1;
        }
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasFlag(nint pointer, nint name) =>
        pointer == MePointer && KeyEquals(name, "seen") ? (byte)1 : (byte)0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInSetFlag(nint pointer, nint name) =>
        FlagCalls.Add("set:" + Text(name));

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInClearFlag(nint pointer, nint name) =>
        FlagCalls.Add("clear:" + Text(name));

    private static readonly List<string> GlobalFlagCalls = new();

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasGlobalFlag(nint name) =>
        KeyEquals(name, "seen") ? (byte)1 : (byte)0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInSetGlobalFlag(nint name) =>
        GlobalFlagCalls.Add("set:" + Text(name));

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInClearGlobalFlag(nint name) =>
        GlobalFlagCalls.Add("clear:" + Text(name));

    private static readonly List<string> ModifierDurationCalls = new();
    private static int _modifierDaysLeftAnswer = 1;
    private static int _modifierDaysLeftDays = 3;
    private static int _modifierChangeAnswer = 1;
    private static int _modifierChangeOutDays = 5;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInModifierDaysLeft(nint pointer, nint name, int* outDays)
    {
        ModifierDurationCalls.Add("days:" + Text(name));
        if (outDays != null) *outDays = _modifierDaysLeftDays;
        return (byte)_modifierDaysLeftAnswer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInModifierReduceDays(nint pointer, nint name, int days, int* outDays)
    {
        ModifierDurationCalls.Add("reduce:" + Text(name) + ":" + days);
        if (outDays != null) *outDays = _modifierChangeOutDays;
        return _modifierChangeAnswer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInModifierExtendDays(nint pointer, nint name, int days, int* outDays)
    {
        ModifierDurationCalls.Add("extend:" + Text(name) + ":" + days);
        if (outDays != null) *outDays = _modifierChangeOutDays;
        return _modifierChangeAnswer;
    }

    private static readonly List<string> TimedFlagCalls = new();
    private static int _flagDaysLeftAnswer = 1;
    private static int _flagDaysLeftDays = 3;
    private static int _flagChangeAnswer = 1;
    private static int _flagChangeOutDays = 4;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInFlagDaysLeft(nint pointer, nint name, int* outDays)
    {
        TimedFlagCalls.Add("days:" + Text(name));
        if (outDays != null) *outDays = _flagDaysLeftDays;
        return (byte)_flagDaysLeftAnswer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInSetTimedFlag(nint pointer, nint name, int days) =>
        TimedFlagCalls.Add("set:" + Text(name) + ":" + days);

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInReduceFlagDays(nint pointer, nint name, int days, int* outDays)
    {
        TimedFlagCalls.Add("reduce:" + Text(name) + ":" + days);
        if (outDays != null) *outDays = _flagChangeOutDays;
        return _flagChangeAnswer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInExtendFlagDays(nint pointer, nint name, int days, int* outDays)
    {
        TimedFlagCalls.Add("extend:" + Text(name) + ":" + days);
        if (outDays != null) *outDays = _flagChangeOutDays;
        return _flagChangeAnswer;
    }

    private static readonly List<string> ArtifactCalls = new();

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasArtifact(nint pointer, nint name)
    {
        ArtifactCalls.Add("has:" + Text(name));
        return pointer == MePointer && KeyEquals(name, "iron_crown") ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInAddArtifact(nint pointer, nint name)
    {
        ArtifactCalls.Add("add:" + Text(name));
        return pointer == MePointer ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInDestroyArtifact(nint pointer, nint name)
    {
        ArtifactCalls.Add("destroy:" + Text(name));
        return pointer == MePointer ? (byte)1 : (byte)0;
    }

    private static int StandInArtifactSetWrite(nint pointer, int index, int* outId, nint outName,
        int nameCapacity, nint outActive, nint outEquipped)
    {
        if (outId != null) *outId = -1;
        if (outName != 0 && nameCapacity > 0) ((byte*)outName)[0] = 0;
        if (outActive != 0) ((byte*)outActive)[0] = 0;
        if (outEquipped != 0) ((byte*)outEquipped)[0] = 0;
        if (pointer != MePointer)
            return -1;
        const int count = 3;
        if (index < 0)
            return count;
        if (index >= count)
            return count;
        if (outName == 0 || nameCapacity <= 0)
            return -1;
        (uint id, string type, bool active, bool equipped) = index switch
        {
            0 => (101u, "iron_crown", true, true),
            1 => (unchecked((uint)-1), "", false, false),
            _ => (0x80000065u, "finger_of_st_john", false, true),
        };
        if (id == unchecked((uint)-1))
            return count;
        byte[] bytes = Encoding.UTF8.GetBytes(type);
        if (bytes.Length + 1 > nameCapacity)
            return -1;
        for (int offset = 0; offset < bytes.Length; ++offset)
            ((byte*)outName)[offset] = bytes[offset];
        ((byte*)outName)[bytes.Length] = 0;
        if (outId != null) *outId = unchecked((int)id);
        if (outActive != 0) ((byte*)outActive)[0] = (byte)(active ? 1 : 0);
        if (outEquipped != 0) ((byte*)outEquipped)[0] = (byte)(equipped ? 1 : 0);
        return count;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInArtifactSet(nint pointer, int index, int* outId, nint outName,
        int nameCapacity, nint outActive, nint outEquipped)
    {
        ArtifactCalls.Add("set:" + index);
        return StandInArtifactSetWrite(pointer, index, outId, outName, nameCapacity, outActive,
            outEquipped);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInOpinionOf(nint pointer, nint other) =>
        pointer == MePointer && other == LiegePointer ? 40 : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint StandInRoot(nint pointer) => MePointer;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint StandInFrom(nint pointer) => LiegePointer;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint StandInPrev(nint pointer) => ChildPointer;

    private static int _scopeProvinceId = (int)ProvincePointer;
    private static int _scopeProvinceCalls;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInScopeProvince(nint pointer)
    {
        ++_scopeProvinceCalls;
        return _scopeProvinceId;
    }

    private static nint _fromfromTitlePointer = (nint)TitlePointer;
    private static int _fromfromTitleCalls;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint StandInScopeFromfromTitle(nint pointer)
    {
        ++_fromfromTitleCalls;
        return _fromfromTitlePointer;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint StandInCharacterPrimaryTitle(nint pointer) =>
        pointer == MePointer ? TitlePointer : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInIsValidScope(nint pointer, int kind) => kind switch
    {
        1 => pointer == MePointer || pointer == LiegePointer || pointer == GrandLiegePointer ||
             pointer == PublicOnlyPointer || pointer == HolderPointer ||
             pointer == NoCulturePointer || pointer == NoCulturePointer2 ||
             pointer == NoDynastyPointer || pointer == NoDynastyPointer2
            ? (byte)1
            : (byte)0,
        2 => pointer == TitlePointer || pointer == KingdomPointer || pointer == EmpirePointer
            ? (byte)1
            : (byte)0,
        3 => pointer == ProvincePointer ? (byte)1 : (byte)0,
        6 => pointer == MePointer || pointer == LiegePointer || pointer == GrandLiegePointer
            ? (byte)1
            : (byte)0,
        _ => 0,
    };

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInLog(int level, byte* text, int length) =>
        Lines.Add(Encoding.UTF8.GetString(text, length));
}
