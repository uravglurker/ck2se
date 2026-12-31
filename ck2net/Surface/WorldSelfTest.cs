using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The world id-set harness: a stand-in host table over a character vector, a province table and a title pool, driven through the static id classes and the net.Characters/Provinces/Titles collections.</summary>
internal static unsafe class WorldSelfTest
{
    private static readonly int[] CharacterIds = { 11, 12, 13, 14 };
    private static readonly nint[] CharacterPointers = { 0x100, 0x108, 0x110, 0x118 };
    private static readonly int[] ProvinceIds = { 1, 2, 4 };
    private static readonly int[] TitleIds = { 0, 5, 9 };
    private static readonly nint[] TitlePointers = { 0x300, 0x308, 0x310, 0x318 };
    private static readonly nint RetiredTitlePointer = 0x318;

    private static readonly int[] Scans = new int[3];
    private static readonly int[] Steps = new int[3];
    private static readonly List<string> Lines = new();
    private static int _failures;
    private static int _characterByIdCalls;
    private static int _titleGetCalls;
    private static bool _titleSevenAllocated;

    private static int Count(int source) => source switch
    {
        0 => CharacterIds.Length,
        1 => ProvinceIds.Length,
        2 => TitleIds.Length,
        _ => 0,
    };

    private static int IdAt(int source, int index) => source switch
    {
        0 => CharacterIds[index],
        1 => ProvinceIds[index],
        2 => TitleIds[index],
        _ => -1,
    };

    private static int IdForPointer(nint pointer)
    {
        for (int index = 0; index < CharacterPointers.Length; ++index)
            if (CharacterPointers[index] == pointer)
                return CharacterIds[index];
        return 0;
    }

    private static bool IsKnownTitlePointer(nint pointer)
    {
        for (int index = 0; index < TitlePointers.Length; ++index)
            if (TitlePointers[index] == pointer)
                return true;
        return false;
    }

    private static bool IsKnownProvince(int id) => id == 1 || id == 2 || id == 4;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInWorldSourceCount(int source, nint caller)
    {
        _ = caller;
        if (source >= 0 && source < Scans.Length)
            ++Scans[source];
        return Count(source);
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInWorldSourceStep(int source, int index, int* outId)
    {
        if (source >= 0 && source < Steps.Length)
            ++Steps[source];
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
        ++_characterByIdCalls;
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
    private static int StandInTitleGet(int id, nint* outTitle)
    {
        ++_titleGetCalls;
        if (outTitle != null)
            *outTitle = 0;
        for (int index = 0; index < TitleIds.Length; ++index)
        {
            if (TitleIds[index] != id)
                continue;
            if (outTitle != null)
                *outTitle = TitlePointers[index];
            return 1;
        }
        if (id == 7 && _titleSevenAllocated)
        {
            if (outTitle != null)
                *outTitle = RetiredTitlePointer;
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
        if (kind == 2)
            return IsKnownTitlePointer(objectPointer) ? (byte)1 : (byte)0;
        if (kind == 3)
            return IsKnownProvince((int)objectPointer) ? (byte)1 : (byte)0;
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInBaseRead(nint objectPointer, int entity, int member, int witness,
        long* outValue)
    {
        if (outValue != null)
            *outValue = 0;
        if (objectPointer == 0)
            return 0;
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
    private static void StandInSetGameThreadExecutor(nint executor)
    {
        _ = executor;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInLog(int level, byte* text, int length)
    {
        _ = level;
        string line = text != null && length > 0
            ? Encoding.UTF8.GetString(text, length)
            : string.Empty;
        lock (Lines)
            Lines.Add(line);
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

    private static int Mark()
    {
        lock (Lines)
            return Lines.Count;
    }

    private static int CountSince(int mark, string needle)
    {
        lock (Lines)
        {
            int count = 0;
            for (int index = mark; index < Lines.Count; ++index)
                if (Lines[index].Contains(needle, StringComparison.Ordinal))
                    ++count;
            return count;
        }
    }

    private static bool Saw(int mark, string needle) => CountSince(mark, needle) > 0;

    public static int Run()
    {
        Console.WriteLine("\n[world: the id set, one array per day, Count is not a scan]");
        _failures = 0;
        lock (Lines)
            Lines.Clear();
        for (int index = 0; index < Scans.Length; ++index)
        {
            Scans[index] = 0;
            Steps[index] = 0;
        }
        _characterByIdCalls = 0;
        _titleGetCalls = 0;
        _titleSevenAllocated = true;

        Ck2NetRuntime.Table previous = default;
        bool hadPrevious = false;
        try
        {
            previous = Ck2NetRuntime.Host;
            hadPrevious = true;
        }
        catch (InvalidOperationException)
        {
        }

        try
        {
            var table = new Ck2NetRuntime.Table
            {
                Version = Ck2NetRuntime.Version,
                WorldSourceCount =
                    (delegate* unmanaged[Cdecl]<int, nint, int>)&StandInWorldSourceCount,
                WorldSourceStep =
                    (delegate* unmanaged[Cdecl]<int, int, int*, int>)&StandInWorldSourceStep,
                CharacterById =
                    (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInCharacterById,
                TitleGet =
                    (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInTitleGet,
                GetId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetId,
                IsValidScope =
                    (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInIsValidScope,
                BaseRead =
                    (delegate* unmanaged[Cdecl]<nint, int, int, int, long*, int>)&StandInBaseRead,
                SetGameThreadExecutor =
                    (delegate* unmanaged[Cdecl]<nint, void>)&StandInSetGameThreadExecutor,
                Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&StandInLog,
            };
            int bound = Ck2NetRuntime.Rebind((nint)(&table));
            Check(bound == Ck2NetRuntime.BindOk, $"the world stand-in table binds (result {bound})");
            if (bound != Ck2NetRuntime.BindOk)
                return _failures;

            GameThreadDispatcher.Attach();
            Check(GameThreadDispatcher.IsGameThread, "the test thread is the attached game thread");

            CheckStaticIdClasses();
            CheckWorldCollections();
            CheckFastPathAndWalk();
            CheckOffGameThread();
        }
        finally
        {
            CoSave.Clear();
            Ck2NetRuntime.EndMod();
            GameThreadDispatcher.Shutdown();
            if (hadPrevious)
            {
                Ck2NetRuntime.Table restored = previous;
                Ck2NetRuntime.Rebind((nint)(&restored));
            }
        }

        return _failures;
    }

    private static void CheckStaticIdClasses()
    {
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
    }

    private static void CheckWorldCollections()
    {
        ICk2Net net = Ck2NetRuntime.Registry;
        Scans[0] = 0;
        Scans[1] = 0;
        Scans[2] = 0;

        Check(net.Characters.Count == 4 && net.Provinces.Count == 3 && net.Titles.Count == 3 &&
              Scans[0] == 0 && Scans[1] == 0 && Scans[2] == 0,
            "net.Characters/Provinces/Titles Count read the day's counts and record no scan");

        var characters = new List<Character>();
        foreach (Character character in net.Characters)
            characters.Add(character);
        Check(characters.Count == 4 && Scans[0] == 1 &&
              characters[0].Id == 11 && characters[1].Id == 12 &&
              characters[3].Id == 14 &&
              characters[0].IsValid && characters[3].IsValid,
            "net.Characters walks the vector order as handles and one foreach is one scan");
        Check(!characters[2].IsValid && characters[2].Id == int.MinValue,
            "a dead character's id enumerates as an empty handle (WorldCharacters keeps dead ids)");
        var secondWalk = new List<int>();
        foreach (Character character in net.Characters)
            secondWalk.Add(character.Id);
        Check(secondWalk.Count == 4 && Scans[0] == 2,
            "a second walk counts as a second scan at the enumerator");

        var provinces = new List<Province>();
        foreach (Province province in net.Provinces)
            provinces.Add(province);
        Check(provinces.Count == 3 && Scans[1] == 1 &&
              provinces[0].Id == 1 && provinces[1].Id == 2 && provinces[2].Id == 4 &&
              provinces.All(province => province.IsValid),
            "net.Provinces walks the table order as valid province handles");

        var titles = new List<Title>();
        foreach (Title title in net.Titles)
            titles.Add(title);
        Check(titles.Count == 3 && Scans[2] == 1 &&
              titles[0].Id == 0 && titles[1].Id == 5 && titles[2].Id == 9 &&
              titles.All(title => title.IsValid),
            "net.Titles walks the title pool ids as title handles, id 0 included");

        Check(net.Characters.ById(11).IsValid && net.Characters.ById(11).Id == 11 &&
              net.Characters.ById(new CharacterId(12)).Id == 12 &&
              !net.Characters.ById(13).IsValid && !net.Characters.ById(999).IsValid,
            "WorldCharacters.ById agrees with the enumeration and answers empty for a dead id");
        Check(net.Provinces.ById(1).IsValid && net.Provinces.ById(new ProvinceId(4)).Id == 4 &&
              !net.Provinces.ById(3).IsValid,
            "WorldProvinces.ById resolves a listed id and answers empty for a missing one");
        Check(net.Titles.ById(5).IsValid && net.Titles.ById(5).Id == 5 &&
              net.Titles.ById(0).Id == 0 && !net.Titles.ById(2).IsValid &&
              net.Titles.ById(2).Id == -1,
            "WorldTitles.ById resolves a pool id and answers the empty handle off the pool");
    }

    private static void CheckFastPathAndWalk()
    {
        ICk2Net net = Ck2NetRuntime.Registry;
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("worldmod");

        Character c11 = net.Characters.ById(11);
        Character c12 = Characters.ById(12);
        c11.Set("visits", 5);
        c12.Set("visits", 0);
        int scansBefore = Scans[0] + Steps[0];
        int byIdBefore = _characterByIdCalls;
        List<int> values = net.Characters.GetAll<int>("visits").ToList();
        Check(values.Count == 2 && values[0] == 5 && values[1] == 0,
            "net.Characters.GetAll returns the stored values in ascending id order");
        Check(Scans[0] + Steps[0] == scansBefore,
            "the world store fast path performs no world source scan");
        Check(_characterByIdCalls - byIdBefore == 2,
            "the world store fast path resolves only the two stored ids");

        var pairs = net.Characters.GetAllWithEntities<int>("visits").ToList();
        Check(pairs.Count == 2 && pairs[0].Entity.Id == 11 && pairs[0].Value == 5 &&
              pairs[1].Entity.Id == 12 && pairs[1].Value == 0 &&
              _characterByIdCalls - byIdBefore == 4,
            "net.Characters.GetAllWithEntities pairs each handle with its value and resolves only the stored ids");

        int extensionByIdBefore = _characterByIdCalls;
        List<int> viaExtension = ((IEnumerable<Character>)net.Characters).GetAll<int>("visits").ToList();
        Check(viaExtension.Count == 2 && viaExtension[0] == 5 && viaExtension[1] == 0 &&
              Scans[0] + Steps[0] == scansBefore &&
              _characterByIdCalls - extensionByIdBefore == 2,
            "the IEnumerable extension over net.Characters takes the same store fast path");

        List<int> walked = new List<Character> { c12, c11 }.GetAll<int>("visits").ToList();
        Check(walked.Count == 2 && walked[0] == 0 && walked[1] == 5 &&
              Scans[0] + Steps[0] == scansBefore,
            "a filtered character list walks in collection order without a world scan");

        Check(net.Characters.GetAll<int>("no_such_key").Count() == 0,
            "net.Characters.GetAll answers an empty snapshot for a key no entity holds");

        Province p1 = net.Provinces.ById(1);
        Province p4 = net.Provinces.ById(4);
        p1.Set("tax", 12);
        p4.Set("tax", 0);
        int provinceScansBefore = Scans[1] + Steps[1];
        List<int> taxes = net.Provinces.GetAll<int>("tax").ToList();
        var provincePairs = net.Provinces.GetAllWithEntities<int>("tax").ToList();
        Check(taxes.Count == 2 && taxes[0] == 12 && taxes[1] == 0 &&
              provincePairs.Count == 2 && provincePairs[0].Entity.Id == 1 &&
              provincePairs[1].Entity.Id == 4 &&
              Scans[1] + Steps[1] == provinceScansBefore,
            "net.Provinces.GetAll/GetAllWithEntities take the store fast path in ascending id order");

        Title t0 = net.Titles.ById(0);
        Title t5 = net.Titles.ById(5);
        t0.Set("holder", "alpha");
        t5.Set("holder", "beta");
        int titleScansBefore = Scans[2] + Steps[2];
        int titleGetBefore = _titleGetCalls;
        List<string> holders = net.Titles.GetAll<string>("holder").ToList();
        var titlePairs = net.Titles.GetAllWithEntities<string>("holder").ToList();
        Check(holders.Count == 2 && holders[0] == "alpha" && holders[1] == "beta" &&
              titlePairs.Count == 2 && titlePairs[0].Entity.Id == 0 &&
              titlePairs[1].Entity.Id == 5,
            "net.Titles.GetAll/GetAllWithEntities take the store fast path in ascending pool id order");
        Check(Scans[2] + Steps[2] == titleScansBefore && _titleGetCalls - titleGetBefore == 4,
            "the title store fast path resolves only the stored ids and performs no world scan");

        Title t7 = net.Titles.ById(7);
        t7.Set("holder", "retired");
        _titleSevenAllocated = false;
        int retiredGetBefore = _titleGetCalls;
        List<string> liveHolders = net.Titles.GetAll<string>("holder").ToList();
        Check(liveHolders.Count == 2 && liveHolders[0] == "alpha" && liveHolders[1] == "beta" &&
              _titleGetCalls - retiredGetBefore == 3,
            "the title store fast path skips a stored id whose pool slot is no longer allocated");
        _titleSevenAllocated = true;

        IEnumerable<int> snapshot = net.Characters.GetAll<int>("visits");
        CoSave.Clear();
        List<int> afterClear = snapshot.ToList();
        Check(afterClear.Count == 2 && afterClear[0] == 5 && afterClear[1] == 0,
            "the GetAll snapshot never touches the store or the world after the call");
        Ck2NetRuntime.EndMod();
    }

    private static void CheckOffGameThread()
    {
        ICk2Net net = Ck2NetRuntime.Registry;
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("worldmod");
        Character c11 = net.Characters.ById(11);
        c11.Set("visits", 5);

        WorldCharacterEnumerator steppedOffThread = net.Characters.GetEnumerator();
        int scansBefore = Scans[0] + Scans[1] + Scans[2];
        int stepsBefore = Steps[0] + Steps[1] + Steps[2];
        int byIdBefore = _characterByIdCalls;
        int titleGetBefore = _titleGetCalls;
        int logMark = Mark();

        int offCount = -1;
        Character offById = default;
        int offEnumeration = -1;
        int offSnapshot = -1;
        bool offMove = true;
        Character offCurrent = default;
        bool offMoveAgain = true;
        int offProvinceCount = -1;
        int offTitleCount = -1;
        Task work = Task.Run(() =>
        {
            offCount = net.Characters.Count;
            offCount = net.Characters.Count;
            offById = net.Characters.ById(11);
            int enumerated = 0;
            foreach (Character character in net.Characters)
                ++enumerated;
            offEnumeration = enumerated;
            offSnapshot = net.Characters.GetAll<int>("visits").Count();
            offMove = steppedOffThread.MoveNext();
            offCurrent = steppedOffThread.Current;
            offMoveAgain = steppedOffThread.MoveNext();
            offProvinceCount = net.Provinces.Count;
            offTitleCount = net.Titles.Count;
        });
        work.Wait();

        Check(offCount == 0 && !offById.IsValid && offById.Id == int.MinValue &&
              offEnumeration == 0 && offSnapshot == 0 &&
              offProvinceCount == 0 && offTitleCount == 0,
            "net.Characters/Provinces/Titles fail closed off the game thread with 0 and empty handles");
        Check(Scans[0] + Scans[1] + Scans[2] == scansBefore &&
              Steps[0] + Steps[1] + Steps[2] == stepsBefore &&
              _characterByIdCalls == byIdBefore && _titleGetCalls == titleGetBefore,
            "an off-thread world call touches no world source and resolves no handle");
        Check(CountSince(logMark, "Characters.Count refused: not on the game thread") == 1 &&
              Saw(logMark, "Characters.ById refused: not on the game thread") &&
              Saw(logMark, "Characters.GetEnumerator refused: not on the game thread") &&
              Saw(logMark, "Characters.GetAll('visits') refused: not on the game thread") &&
              Saw(logMark, "Provinces.Count refused: not on the game thread") &&
              Saw(logMark, "Titles.Count refused: not on the game thread"),
            "off-game-thread world calls log one deduped line naming the call");
        Check(!offMove && !offById.IsValid && offCurrent.Id == int.MinValue && !offMoveAgain &&
              CountSince(logMark, "Characters.MoveNext refused: not on the game thread") == 1,
            "an enumerator obtained on the game thread stops off-thread with one line and a default Current");
        Check(!steppedOffThread.MoveNext(),
            "a refused enumerator stays stopped back on the game thread");
        Ck2NetRuntime.EndMod();
    }
}
