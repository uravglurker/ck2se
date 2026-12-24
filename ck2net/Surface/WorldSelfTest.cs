using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The world id-set harness: a stand-in host table over four character ids and three province ids, driven through Characters and Provinces.</summary>
internal static unsafe class WorldSelfTest
{
    private static readonly int[] CharacterIds = { 11, 12, 13, 14 };
    private static readonly nint[] CharacterPointers = { 0x100, 0x108, 0x110, 0x118 };
    private static readonly int[] ProvinceIds = { 1, 2, 4 };

    private static readonly int[] Scans = new int[2];
    private static int _failures;

    private static int Count(int source) => source == 0 ? CharacterIds.Length : ProvinceIds.Length;

    private static int IdAt(int source, int index) =>
        source == 0 ? CharacterIds[index] : ProvinceIds[index];

    private static int IdForPointer(nint pointer)
    {
        for (int index = 0; index < CharacterPointers.Length; ++index)
            if (CharacterPointers[index] == pointer)
                return CharacterIds[index];
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInWorldSourceCount(int source, nint caller)
    {
        if (source >= 0 && source < Scans.Length)
            ++Scans[source];
        return Count(source);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInWorldSourceStep(int source, int index, int* outId)
    {
        if (outId != null)
            *outId = -1;
        int count = Count(source);
        if (outId != null && index >= 0 && index < count)
            *outId = IdAt(source, index);
        return count;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInCharacterById(int id, nint* outCharacter)
    {
        if (outCharacter != null)
            *outCharacter = 0;
        if (id == 13)
            return 0;  // dead: the native entry answers 0 and null
        for (int index = 0; index < CharacterIds.Length; ++index)
        {
            if (CharacterIds[index] != id)
                continue;
            if (outCharacter != null)
                *outCharacter = CharacterPointers[index];
            return 1;
        }
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetId(nint character) => IdForPointer(character);

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInIsValidScope(nint objectPointer, int kind)
    {
        if (kind == 1)
        {
            int id = IdForPointer(objectPointer);
            return id != 0 && id != 13 ? (byte)1 : (byte)0;
        }
        if (kind == 3)
        {
            int id = (int)objectPointer;
            return id == 1 || id == 2 || id == 4 ? (byte)1 : (byte)0;
        }
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInBaseRead(nint objectPointer, int entity, int member, int witness,
        long* outValue)
    {
        if (outValue != null)
            *outValue = 0;
        if (entity != 0)
            return -1;
        int id = IdForPointer(objectPointer);
        if (member == 30 && witness == 12905)
        {
            if (outValue != null)
                *outValue = id;
            return 1;
        }
        if (member == 50 && witness == 19203)
        {
            if (outValue != null)
                *outValue = id != 0 && id != 13 ? 1 : 0;
            return 1;
        }
        return -1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInLog(int level, byte* text, int length)
    {
        _ = level;
        _ = text;
        _ = length;
    }

    private static void Check(bool condition, string what)
    {
        if (condition)
        {
            Console.WriteLine("  ok    " + what);
        }
        else
        {
            ++_failures;
            Console.WriteLine("  FAIL  " + what);
        }
    }

    public static int Run()
    {
        Console.WriteLine("\n[world: the id set, one array per day, Count is not a scan]");
        Scans[0] = 0;
        Scans[1] = 0;

        var table = new Ck2NetRuntime.Table
        {
            Version = Ck2NetRuntime.Version,
            WorldSourceCount =
                (delegate* unmanaged[Cdecl]<int, nint, int>)&StandInWorldSourceCount,
            WorldSourceStep =
                (delegate* unmanaged[Cdecl]<int, int, int*, int>)&StandInWorldSourceStep,
            CharacterById =
                (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInCharacterById,
            GetId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetId,
            IsValidScope =
                (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInIsValidScope,
            BaseRead =
                (delegate* unmanaged[Cdecl]<nint, int, int, int, long*, int>)&StandInBaseRead,
            Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&StandInLog,
        };
        int bound = Ck2NetRuntime.Rebind((nint)(&table));
        Check(bound == Ck2NetRuntime.BindOk, $"the world stand-in table binds (result {bound})");
        if (bound != Ck2NetRuntime.BindOk)
            return _failures;

        Check(Characters.Count == 4 && Scans[0] == 0,
            "Characters.Count reads the day's array and records no scan");
        var seen = new List<int>();
        foreach (CharacterId id in Characters.Ids)
            seen.Add(id.Value);
        Check(seen.Count == 4 && seen[0] == 11 && seen[3] == 14 && Scans[0] == 1,
            "one foreach is one scan and the ids arrive in vector order");

        Character live = Characters.ById(11);
        Character dead = Characters.ById(13);
        Check(live.IsValid && live.Id == 11 && !dead.IsValid,
            "ById resolves a live id and answers an empty handle for a dead one");
        Check(Characters.ById(new CharacterId(12)).Id == 12,
            "the CharacterId form re-resolves the same way");

        Check(Provinces.Count == 3 && Scans[1] == 0,
            "Provinces.Count reads the day's array and records no scan");
        var provinces = new List<int>();
        foreach (ProvinceId id in Provinces.Ids)
            provinces.Add(id.Value);
        Check(provinces.Count == 3 && provinces[0] == 1 && provinces[2] == 4 && Scans[1] == 1,
            "the province walk is one scan and skips the placeholder and the null slot");
        Check(Provinces.ById(1).IsValid && !Provinces.ById(3).IsValid,
            "Provinces.ById asks the world table: id 1 is a province, id 3 is not");

        return _failures;
    }
}
