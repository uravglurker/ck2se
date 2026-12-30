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
    private static int _containerStateCalls;

    private static int ContainerCountCore(nint character, int container)
    {
        if (container < 0 || container > 3)
            return -1;
        if (character != MePointer)
            return 0;
        return container switch
        {
            0 => _titles.Length,
            1 => 2,
            2 => 1,
            _ => 0,
        };
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInContainerCount(nint character, int container)
    {
        ++_containerStateCalls;
        return ContainerCountCore(character, container);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInContainerStep(nint character, int container, int index, nint outElement)
    {
        ++_containerStateCalls;
        int count = ContainerCountCore(character, container);
        if (outElement != 0 && index >= 0 && index < count)
        {
            nint value = container switch
            {
                0 => _titles[index],
                1 => index == 0 ? VassalPointer : VassalPointer2,
                2 => ChildPointer,
                _ => 0,
            };
            *(nint*)outElement = value;
        }
        return count;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInTitleRank(nint title) => title switch
    {
        EmpirePointer => 5,
        KingdomPointer => 4,
        TitlePointer => 2,
        _ => 0,
    };

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static unsafe int StandInTitleGet(int id, nint* outTitle)
    {
        if (outTitle == null)
            return 0;
        nint title = id switch
        {
            42 => TitlePointer,
            7 => KingdomPointer,
            9 => EmpirePointer,
            _ => 0,
        };
        *outTitle = title;
        return title != 0 ? 1 : 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static unsafe int StandInTitleName(nint title, byte* buffer, int capacity)
    {
        if (title != TitlePointer || buffer == null || capacity <= 0)
            return -1;
        const string name = "Mopsouest\u00eda";
        int written = Encoding.UTF8.GetBytes(name, new Span<byte>(buffer, capacity - 1));
        buffer[written] = 0;
        return written;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static unsafe int StandInCharacterName(nint character, byte* buffer, int capacity)
    {
        if (character != MePointer || buffer == null || capacity <= 0)
            return -1;
        const string name = "Al\u00edcia";
        int written = Encoding.UTF8.GetBytes(name, new Span<byte>(buffer, capacity - 1));
        buffer[written] = 0;
        return written;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInTitleId(nint title) => title switch
    {
        EmpirePointer => 9,
        KingdomPointer => 7,
        TitlePointer => 42,
        _ => -1,
    };

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static nint StandInTitleHolder(nint title) => title switch
    {
        EmpirePointer => MePointer,
        TitlePointer => HolderPointer,
        _ => 0,
    };

    [MethodImpl(MethodImplOptions.NoInlining)]
    private static int MeasureTitleWalk(Character me, int sweeps)
    {
        int hits = 0;
        for (int sweep = 0; sweep < sweeps; ++sweep)
        {
            foreach (Title title in me.Titles)
                if (title.Rank == TitleRank.Empire)
                    ++hits;
        }
        return hits;
    }

    private static void RunContainerCases(Character me)
    {
        _titles = new nint[] { TitlePointer, KingdomPointer, EmpirePointer };

        // Three titles, filtered by rank through the enum.
        Check(me.Titles.Count == 3, "Titles.Count is three from one native call");
        Check(me.Titles.First().Id == 42,
            "a walked title carries its pool id, not the 0 a bare scope would");
        Title[] empires = me.Titles.Where(t => t.Rank == TitleRank.Empire).ToArray();
        Check(empires.Length == 1 && empires[0].Rank == TitleRank.Empire,
            "Where(t => t.Rank == TitleRank.Empire) finds the one empire of three titles");
        Check(me.Titles.Count(t => t.Rank == TitleRank.Duchy) == 0,
            "no title is a duchy: the enum filter answers 0, not a string compare");
        Check(me.Titles.ToArray().Length == 3, "ToArray takes the same three");
        Check(default(Title).Rank == TitleRank.None, "an empty title has no rank");

        // Count before a walk, and each container's own count.
        Check(me.Vassals.Count == 2 && me.Children.Count == 1 && me.Courtiers.Count == 0,
            "vassal, child and courtier counts come from the same entry");
        int vassals = 0;
        foreach (Character vassal in me.Vassals)
            ++vassals;
        Check(vassals == 2, "a vassal walk visits two characters and allocates nothing");

        // One call per step: the enumerator asks again instead of holding a position.
        _containerStateCalls = 0;
        foreach (Title title in me.Titles)
            _ = title.Rank;
        Check(_containerStateCalls == 4,
            $"three titles take four step calls - three elements and the end test ({_containerStateCalls})");

        // The measured walk: 1000 titles, a direct foreach and a rank read per element.
        var thousand = new nint[1000];
        for (int index = 0; index < thousand.Length; ++index)
            thousand[index] = index % 100 == 99 ? EmpirePointer : TitlePointer;
        _titles = thousand;

        int warm = 0;
        for (int sweep = 0; sweep < 50; ++sweep)
        {
            foreach (Title title in me.Titles)
                if (title.Rank == TitleRank.Empire)
                    ++warm;
        }

        const int Sweeps = 200;
        _ = MeasureTitleWalk(me, Sweeps);
        long startTicks = Stopwatch.GetTimestamp();
        long beforeBytes = GC.GetAllocatedBytesForCurrentThread();
        int hits = MeasureTitleWalk(me, Sweeps);
        long afterBytes = GC.GetAllocatedBytesForCurrentThread();
        long endTicks = Stopwatch.GetTimestamp();
        double nsPerElement = Stopwatch.GetElapsedTime(startTicks, endTicks).TotalMilliseconds *
            1_000_000.0 / (Sweeps * 1000.0);
        Console.WriteLine(
            $"[container] 1000 titles, {Sweeps} walks: {nsPerElement:F1} ns/element, " +
            $"{afterBytes - beforeBytes} bytes allocated for {Sweeps} walks");
        Check(hits == Sweeps * 10 && afterBytes == beforeBytes,
            "the 1000-title walk finds its ten empires and allocates nothing per walk");

        // Warm the LINQ path first: its first call pays the iterator's JIT.
        _ = me.Titles.Where(t => t.Rank == TitleRank.Empire).Count();

        long linqBefore = GC.GetAllocatedBytesForCurrentThread();
        var linqWatch = Stopwatch.StartNew();
        int linqHits = me.Titles.Where(t => t.Rank == TitleRank.Empire).Count();
        linqWatch.Stop();
        long linqBytes = GC.GetAllocatedBytesForCurrentThread() - linqBefore;
        Console.WriteLine(
            $"[container] LINQ Where(...).Count() over 1000: {linqBytes} bytes, " +
            $"{linqWatch.Elapsed.TotalMilliseconds * 1_000_000.0 / 1000.0:F1} ns/element");
        Check(linqHits == 10 && linqBytes > 0,
            "LINQ needs its own allocations, which is why ToArray and foreach stay available");

        _titles = new nint[] { TitlePointer, KingdomPointer, EmpirePointer };
        var seen = new List<nint>();
        TitleEnumerator walk = me.Titles.GetEnumerator();
        while (walk.MoveNext())
        {
            seen.Add(walk.Current.Pointer);
            if (seen.Count == 2)
            {
                var grown = new nint[4];
                Array.Copy(_titles, grown, 3);
                grown[3] = EmpirePointer;
                _titles = grown;  // push_back: begin points at a new buffer
            }
        }
        Check(seen.Count == 4 && seen[3] == EmpirePointer,
            "a push_back mid-walk is visited: the walk follows the live set, not a cached one");

        _titles = new nint[] { TitlePointer, KingdomPointer, EmpirePointer, EmpirePointer };
        seen.Clear();
        walk = me.Titles.GetEnumerator();
        while (walk.MoveNext())
        {
            seen.Add(walk.Current.Pointer);
            if (seen.Count == 2)
            {
                var shrunk = new nint[3];
                shrunk[0] = _titles[0];
                shrunk[1] = _titles[2];
                shrunk[2] = _titles[3];
                _titles = shrunk;  // erase(1): the set is live [0, 2, 3]
            }
        }
        Check(seen.Count == 3 && seen[0] == TitlePointer && seen[2] == EmpirePointer,
            "a removal mid-walk stops at the live end and visits the shifted set");

        _titles = new nint[] { TitlePointer, KingdomPointer, EmpirePointer };
    }

    private static void CheckLayout()
    {
        Check(Unsafe.SizeOf<Scope>() == 16, "Scope is 16 bytes");
        Check(Enum.GetUnderlyingType(typeof(ScopeKind)) == typeof(int), "ScopeKind is an int");
        Check(Marshal.OffsetOf<Scope>("_pointer").ToInt64() == 0, "Scope pointer is at +0");
        Check(Marshal.OffsetOf<Scope>("_kind").ToInt64() == 8, "Scope kind is at +8");
        Check(Marshal.OffsetOf<Scope>("_id").ToInt64() == 12, "Scope id is at +12");

        CheckHandleLayout<Character>("Character");
        CheckHandleLayout<Title>("Title");
        CheckHandleLayout<Province>("Province");
        CheckHandleLayout<BloodlineInstance>("BloodlineInstance");
    }

    private static void CheckHandleLayout<T>(string name) where T : struct
    {
        FieldInfo[] fields = typeof(T).GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic);
        Check(fields.Length == 1 && fields[0].FieldType == typeof(Scope), $"{name} is exactly one Scope field");
        if (fields.Length == 1)
            Check(Marshal.OffsetOf<T>(fields[0].Name).ToInt64() == 0, $"{name}'s Scope field is at +0");
        Check(Unsafe.SizeOf<T>() == Unsafe.SizeOf<Scope>(), $"{name} is the size of Scope");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInScopeLink(nint scope, nint key, nint objectPointer, nint kindPointer)
    {
        *(nint*)objectPointer = 0;
        *(int*)kindPointer = 0;

        if (KeyEquals(key, "liege"))
        {
            if (scope == MePointer)
            {
                *(nint*)objectPointer = LiegePointer;
                *(int*)kindPointer = (int)ScopeKind.Character;
                return 1;
            }
            if (scope == LiegePointer)
            {
                *(nint*)objectPointer = GrandLiegePointer;
                *(int*)kindPointer = (int)ScopeKind.Character;
                return 1;
            }
            return 0;
        }
        if (KeyEquals(key, "primary_title"))
        {
            *(nint*)objectPointer = TitlePointer;
            *(int*)kindPointer = (int)ScopeKind.Title;
            return 1;
        }
        if (KeyEquals(key, "null_character"))
        {
            *(nint*)objectPointer = NullCharacterPointer;
            *(int*)kindPointer = (int)ScopeKind.Character;
            return 1;
        }
        if (KeyEquals(key, "capital"))
        {
            *(nint*)objectPointer = ProvincePointer;
            *(int*)kindPointer = (int)ScopeKind.Province;
            return 1;
        }
        if (KeyEquals(key, "empty_province"))
        {
            *(nint*)objectPointer = EmptyProvincePointer;
            *(int*)kindPointer = (int)ScopeKind.Province;
            return 1;
        }
        if (KeyEquals(key, "new_bloodline"))
        {
            *(nint*)objectPointer = BloodlinePointer;
            *(int*)kindPointer = (int)ScopeKind.Bloodline;
            return 1;
        }
        if (KeyEquals(key, "religion_head"))
        {
            if (scope == MePointer)
            {
                *(nint*)objectPointer = MePointer;
                *(int*)kindPointer = (int)ScopeKind.Character;
                return 1;
            }
            if (scope == GrandLiegePointer)
            {
                *(nint*)objectPointer = LiegePointer;
                *(int*)kindPointer = (int)ScopeKind.Character;
                return 1;
            }
            return 0;
        }
        if (KeyEquals(key, "father"))
            return 0;
        if (KeyEquals(key, "holder_scope"))
        {
            *(nint*)objectPointer = HolderPointer;
            *(int*)kindPointer = (int)ScopeKind.Character;
            return 1;
        }
        if (KeyEquals(key, "owner"))
        {
            *(nint*)objectPointer = OwnerPointer;
            *(int*)kindPointer = (int)ScopeKind.Character;
            return 1;
        }
        if (KeyEquals(key, "fromfrom"))
        {
            *(nint*)objectPointer = FromfromPointer;
            *(int*)kindPointer = (int)ScopeKind.Character;
            return 1;
        }
        return -1;
    }

    private static bool KeyEquals(nint key, string expected)
    {
        byte* text = (byte*)key;
        for (int index = 0; index < expected.Length; ++index)
        {
            if (text[index] != (byte)expected[index])
                return false;
        }
        return text[expected.Length] == 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetId(nint pointer)
    {
        ++_getIdCalls;
        return IdOf(pointer);
    }

    private static int IdOf(nint pointer) => pointer switch
    {
        MePointer => MeId,
        HolderPointer => MeId,
        LiegePointer => LiegeId,
        GrandLiegePointer => GrandLiegeId,
        PublicOnlyPointer => 14,
        _ => 0,
    };

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInBaseRead(nint pointer, int entity, int member, int witness, long* outValue)
    {
        if (pointer == 0)
            return 0; // an empty handle: nothing read
        if (entity != Character.kEntityCharacter)
            return -1;
        if (member == Character.kIsValid && witness == Character.kIsValidWitness)
        {
            *outValue = pointer == MePointer || pointer == LiegePointer ||
                        pointer == GrandLiegePointer || pointer == PublicOnlyPointer ||
                        pointer == HolderPointer || pointer == SameNameGroupPointer ||
                        pointer == NoCulturePointer || pointer == NoCulturePointer2 ||
                        pointer == NoDynastyPointer || pointer == NoDynastyPointer2
                ? 1
                : 0;
            return 1;
        }
        if (member == Character.kId && witness == Character.kIdWitness)
        {
            *outValue = IdOf(pointer);
            return 1;
        }
        if (member == Character.kBaseFertility && witness == Character.kBaseFertilityWitness)
        {
            *outValue = 500;
            return 1;
        }
        if (member == Character.kFertilityMilli && witness == Character.kFertilityMilliWitness)
        {
            *outValue = pointer == MePointer ? 5000 : 500;
            return 1;
        }
        if (member == Character.kDynasty && witness == Character.kDynastyWitness)
        {
            if (pointer == MePointer || pointer == LiegePointer)
            {
                *outValue = DynastyA;
                return 1;
            }
            if (pointer == GrandLiegePointer)
            {
                *outValue = DynastyB;
                return 1;
            }
            if (pointer == NoDynastyPointer || pointer == NoDynastyPointer2)
            {
                *outValue = NoDynastyObject;
                return 1;
            }
            return -1;
        }
        if (member == Character.kCultureGroup)
        {
            if (pointer == MePointer || pointer == LiegePointer)
            {
                *outValue = (long)NorthGermanicGroupPointer;
                return 1;
            }
            if (pointer == GrandLiegePointer)
            {
                *outValue = (long)LatinGroupPointer;
                return 1;
            }
            if (pointer == SameNameGroupPointer)
            {
                *outValue = (long)NorthGermanicGroupPointer2;
                return 1;
            }
            if (pointer == NoCulturePointer || pointer == NoCulturePointer2)
            {
                *outValue = 0;
                return 1;
            }
            return -1;
        }
        return -1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetLearning(nint pointer) => pointer == MePointer ? 12 : 0;
}
