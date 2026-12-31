using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The co-save harness: the per-mod bag store, the entity and collective API, and the .cosave file helpers over a stand-in host table and temp folders.</summary>
internal static unsafe class CoSaveSelfTest
{
    private const int CharacterId42 = 42;
    private const int CharacterId43 = 43;
    private const int DeadCharacterId = 44;

    private static readonly nint[] CharacterPointers = { 0x100, 0x108 };
    private static readonly int[] CharacterIds = { CharacterId42, CharacterId43 };
    private static readonly int[] ProvinceIds = { 1, 2, 7 };
    private static readonly int[] TitleIds = { 0, 5, 9 };
    private static readonly nint[] TitlePointers = { 0x300, 0x308, 0x310 };

    private static readonly List<string> Lines = new();
    private static readonly List<int> Levels = new();
    private static int _failures;
    private static int _characterByIdCalls;
    private static int _worldSourceCalls;
    private static int _baseReadCalls;
    private static int _fakeWorldEnumerations;
    private static int _tempCounter;

    private static ICk2Net Net => Ck2NetRuntime.Registry;

    private sealed class BagState
    {
        public string Name { get; set; } = string.Empty;

        public int Count { get; set; }

        public bool Flag;

        [JsonIgnore]
        public string Ignored { get; set; } = "default";

        public List<string> Tags { get; set; } = new();

        public Dictionary<string, int> Extra { get; set; } = new();

        public int[]? Numbers { get; set; }

        public BagNested? Nested { get; set; }
    }

    private sealed class BagNested
    {
        public string? Tag { get; set; }

        public long Value { get; set; }
    }

    private sealed class CycleNode
    {
        public object? Self;
    }

    private struct FakeWorldCharacters : IEnumerable<Character>, IWorldEntitySet
    {
        public CoSaveEntityKind Kind => CoSaveEntityKind.Character;

        public IEnumerator<Character> GetEnumerator()
        {
            ++_fakeWorldEnumerations;
            return Enumerable.Empty<Character>().GetEnumerator();
        }

        IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
    }

    private static int IdForPointer(nint pointer)
    {
        for (int index = 0; index < CharacterPointers.Length; ++index)
            if (CharacterPointers[index] == pointer)
                return CharacterIds[index];
        return 0;
    }

    private static bool IsKnownProvince(int id) => id == 1 || id == 2 || id == 7;

    private static bool IsKnownTitlePointer(nint pointer)
    {
        for (int index = 0; index < TitlePointers.Length; ++index)
            if (TitlePointers[index] == pointer)
                return true;
        return false;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInLog(int level, byte* text, int length)
    {
        string line = text != null && length > 0
            ? Encoding.UTF8.GetString(text, length)
            : string.Empty;
        lock (Lines)
        {
            Lines.Add(line);
            Levels.Add(level);
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetId(nint character) => IdForPointer(character);

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInCharacterById(int id, nint* outCharacter)
    {
        Interlocked.Increment(ref _characterByIdCalls);
        if (outCharacter != null)
            *outCharacter = 0;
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
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInIsValidScope(nint objectPointer, int kind)
    {
        switch (kind)
        {
            case 1:
                return IdForPointer(objectPointer) > 0 ? (byte)1 : (byte)0;
            case 2:
                return IsKnownTitlePointer(objectPointer) ? (byte)1 : (byte)0;
            case 3:
                return IsKnownProvince((int)(long)objectPointer) ? (byte)1 : (byte)0;
            default:
                return 0;
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInBaseRead(nint objectPointer, int entity, int member, int witness, long* outValue)
    {
        Interlocked.Increment(ref _baseReadCalls);
        if (outValue != null)
            *outValue = 0;
        if (objectPointer == 0)
            return 0;
        if (entity != 0)
            return -1;
        int id = IdForPointer(objectPointer);
        if (id == 0)
            return -1;
        if (member == 30 && witness == 12905)
        {
            if (outValue != null)
                *outValue = id;
            return 1;
        }
        if (member == 50 && witness == 19203)
        {
            if (outValue != null)
                *outValue = 1;
            return 1;
        }
        return -1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInWorldSourceCount(int source, nint caller)
    {
        _ = source;
        _ = caller;
        Interlocked.Increment(ref _worldSourceCalls);
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInWorldSourceStep(int source, int index, int* outId)
    {
        _ = source;
        _ = index;
        if (outId != null)
            *outId = -1;
        Interlocked.Increment(ref _worldSourceCalls);
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInSetGameThreadExecutor(nint executor)
    {
        _ = executor;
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

    private static int TotalLines(string needle)
    {
        lock (Lines)
        {
            int count = 0;
            foreach (string line in Lines)
                if (line.Contains(needle, StringComparison.Ordinal))
                    ++count;
            return count;
        }
    }

    private static string FirstLineSince(int mark, string needle)
    {
        lock (Lines)
        {
            for (int index = mark; index < Lines.Count; ++index)
                if (Lines[index].Contains(needle, StringComparison.Ordinal))
                    return Lines[index];
            return string.Empty;
        }
    }

    private static bool Saw(int mark, string needle) => CountSince(mark, needle) > 0;

    private static int CountAtLevelSince(int mark, string needle, int level)
    {
        lock (Lines)
        {
            int count = 0;
            int end = Math.Min(Lines.Count, Levels.Count);
            for (int index = mark; index < end; ++index)
                if (Levels[index] == level && Lines[index].Contains(needle, StringComparison.Ordinal))
                    ++count;
            return count;
        }
    }

    private static bool SawAtLevel(int mark, string needle, int level) =>
        CountAtLevelSince(mark, needle, level) > 0;

    private static string NewFolder(string root, string name)
    {
        ++_tempCounter;
        string path = Path.Combine(root, name + "-" + _tempCounter.ToString(CultureInfo.InvariantCulture));
        Directory.CreateDirectory(path);
        return path;
    }

    public static int Run()
    {
        Console.WriteLine("\n[co-save: store, entity API and .cosave helpers]");
        _failures = 0;
        lock (Lines)
        {
            Lines.Clear();
            Levels.Clear();
        }
        _characterByIdCalls = 0;
        _worldSourceCalls = 0;
        _baseReadCalls = 0;
        _fakeWorldEnumerations = 0;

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

        string tempRoot = Path.Combine(Path.GetTempPath(),
            "ck2net-cosave-" + Environment.ProcessId.ToString(CultureInfo.InvariantCulture));
        try
        {
            if (Directory.Exists(tempRoot))
                Directory.Delete(tempRoot, true);
            Directory.CreateDirectory(tempRoot);

            var table = new Ck2NetRuntime.Table
            {
                Version = Ck2NetRuntime.Version,
                Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&StandInLog,
                GetId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetId,
                IsValidScope = (delegate* unmanaged[Cdecl]<nint, int, byte>)&StandInIsValidScope,
                BaseRead = (delegate* unmanaged[Cdecl]<nint, int, int, int, long*, int>)&StandInBaseRead,
                CharacterById = (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInCharacterById,
                TitleGet = (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInTitleGet,
                WorldSourceCount = (delegate* unmanaged[Cdecl]<int, nint, int>)&StandInWorldSourceCount,
                WorldSourceStep = (delegate* unmanaged[Cdecl]<int, int, int*, int>)&StandInWorldSourceStep,
                SetGameThreadExecutor = (delegate* unmanaged[Cdecl]<nint, void>)&StandInSetGameThreadExecutor,
            };
            Ck2NetRuntime.FillUnsetTableWords(ref table);
            int bindCode = Ck2NetRuntime.Bind((nint)(&table));
            int bound = Ck2NetRuntime.Rebind((nint)(&table));
            Check(bound == Ck2NetRuntime.BindOk,
                $"the co-save stand-in table binds (bind {bindCode}, rebind {bound})");
            if (bound != Ck2NetRuntime.BindOk)
                return _failures;

            GameThreadDispatcher.Attach();
            Check(GameThreadDispatcher.IsGameThread, "the test thread is the attached game thread");

            CoSave.Clear();
            CheckStoreAndApi();
            CheckEntityApi();
            CheckCollections();
            CheckWorldFastPath();
            CheckSerializationAndErrors(tempRoot);
            CheckIdentity(tempRoot);
            CheckMismatchTable(tempRoot);
            CheckAtomicAndRotation(tempRoot);
            CheckIronmanAndLifecycle(tempRoot);
            CheckThreadRules();
        }
        finally
        {
            CoSave.Clear();
            Ck2NetRuntime.EndMod();
            Ck2NetRuntime.ExitCallerMod(null);
            GameThreadDispatcher.Shutdown();
            try
            {
                if (Directory.Exists(tempRoot))
                    Directory.Delete(tempRoot, true);
            }
            catch (Exception)
            {
            }
            if (hadPrevious)
            {
                Ck2NetRuntime.Table restored = previous;
                Ck2NetRuntime.Rebind((nint)(&restored));
            }
        }

        Console.WriteLine(_failures == 0
            ? "co-save self-test: ok"
            : "co-save self-test: " + _failures + " failure(s)");
        return _failures;
    }

    private static void CheckStoreAndApi()
    {
        CoSave.Clear();
        Ck2NetRuntime.EndMod();
        Ck2NetRuntime.EnterCallerMod(null);
        Ck2NetRuntime.BeginMod("moda");

        Check(Net.Get<int>("missing") == 0, "a missing global key answers default(T)");
        Check(!Net.Has("missing"), "Has is false for a missing global key");
        Check(!Net.TryGet<int>("missing", out int missingValue) && missingValue == 0,
            "TryGet is false and default for a missing global key");

        Net.Set("zero", 0);
        Check(Net.Has("zero") && Net.TryGet("zero", out int zero) && zero == 0 && Net.Get<int>("zero") == 0,
            "a stored 0 round-trips and Has/TryGet distinguish it from missing");
        Net.Set("flag", false);
        Check(Net.Has("flag") && Net.TryGet("flag", out bool flag) && !flag && Net.Get<bool>("flag") == false,
            "a stored false round-trips and TryGet yields it");
        Net.Set<string?>("note", null);
        Check(Net.Has("note") && Net.TryGet<string?>("note", out string? note) && note is null &&
              Net.Get<string?>("note") is null,
            "a stored null round-trips and Has/TryGet distinguish it from missing");

        Net.Set("counter", 1);
        Net.Set("counter", 2);
        Check(Net.Get<int>("counter") == 2, "Set overwrites an earlier value");

        int mark = Mark();
        Net.Set<int>("", 1);
        Check(Saw(mark, "the key is empty"), "an empty key is refused with one line");
        Check(!Net.Has(""), "an empty key is not visible to Has either");
        int longMark = Mark();
        Net.Set(new string('a', 513), 1);
        Check(Saw(longMark, "over the 512-byte limit"), "a key over 512 bytes is refused with one line");
        int nullMark = Mark();
        Check(Net.Get<int>(null!) == 0, "a null key answers default");
        Check(Saw(nullMark, "Get refused: the key is empty"),
            "a null key is refused with one line naming the call");

        Ck2NetRuntime.EndMod();
        Ck2NetRuntime.EnterCallerMod("modb");
        Net.Set("counter", 100);
        Net.Set("only_b", 9);
        Check(Net.Get<int>("counter") == 100, "a second mod reads its own value for the same key");
        Ck2NetRuntime.ExitCallerMod(null);
        Ck2NetRuntime.BeginMod("moda");
        Check(Net.Get<int>("counter") == 2 && !Net.Has("only_b") && Net.Get<int>("only_b") == 0,
            "keys are private per mod (no cross-mod read)");

        Ck2NetRuntime.EndMod();
        Ck2NetRuntime.EnterCallerMod(null);
        int noModMark = Mark();
        Check(Net.Get<int>("counter") == 0, "a global Get with no ambient mod answers default");
        Check(Saw(noModMark, "no calling mod") && Saw(noModMark, "Get('counter')"),
            "the no-mod refusal names the call and key");
        int noModLines = TotalLines("no calling mod");
        Net.Set("counter", 7);
        Check(CountSince(noModMark, "no calling mod") == 2, "a no-mod Set refusal writes one more line");
        Net.Set("counter", 7);
        Check(TotalLines("no calling mod") == noModLines + 1, "a repeated no-mod refusal is deduped");
        Ck2NetRuntime.BeginMod("moda");
        Check(Net.Get<int>("counter") == 2, "a refused no-mod Set left the store untouched");
        Ck2NetRuntime.EndMod();
    }

    private static void CheckEntityApi()
    {
        Ck2NetRuntime.BeginMod("moda");
        Character c42 = Characters.ById(CharacterId42);
        Character c43 = Characters.ById(CharacterId43);
        Check(c42.IsValid && c42.Id == CharacterId42 && c43.Id == CharacterId43,
            "the stand-in resolves the two live characters");

        c42.Set("visits", 5);
        Check(c42.Get<int>("visits") == 5 && c42.Has("visits") &&
              c42.TryGet<int>("visits", out int visits) && visits == 5,
            "a character Set/Get/TryGet/Has round-trips");
        Check(c42.Get<int>("missing") == 0 && !c42.Has("missing") && !c42.TryGet<int>("missing", out _),
            "a missing character key answers default/false");
        c43.Set("visits", 0);
        Check(c43.Has("visits") && c43.Get<int>("visits") == 0 && c42.Get<int>("visits") == 5,
            "the same key on two characters is scoped by character id");
        c42.Set("note", (string?)null);
        Check(c42.Has("note") && c42.Get<string?>("note") is null &&
              c42.TryGet<string?>("note", out string? note) && note is null,
            "a stored null on a character is distinct from missing");

        Province p1 = Ck2NetRuntime.ProvinceFromId(1);
        Province p2 = Ck2NetRuntime.ProvinceFromId(2);
        Check(p1.IsValid && p1.Id == 1, "the stand-in resolves province 1");
        p1.Set("tax", 12);
        p2.Set("tax", 0);
        Check(p1.Get<int>("tax") == 12 && p1.Has("tax") && p2.Get<int>("tax") == 0 && p2.Has("tax"),
            "province values round-trip and are scoped by province id");

        Title t0 = Title.Get(0);
        Title t5 = Title.Get(5);
        Check(t0.IsValid && t0.Id == 0 && t5.IsValid && t5.Id == 5,
            "title id 0 is a valid pool id beside title 5");
        t0.Set("holder", "alpha");
        t5.Set("holder", "beta");
        Check(t0.Get<string>("holder") == "alpha" && t5.Get<string>("holder") == "beta" &&
              t0.Has("holder") && t5.Has("holder"),
            "title values round-trip and are scoped by title id");

        int charMark = Mark();
        Character empty = default;
        Check(empty.Get<int>("bad") == 0 && !empty.Has("bad") && !empty.TryGet<int>("bad", out _),
            "an empty character handle answers default/false");
        empty.Set("bad", 1);
        Check(Saw(charMark, "Character.Get('bad')") && Saw(charMark, "the handle is empty or invalid"),
            "an empty character handle is refused with one line naming kind and key");
        Character dead = Characters.ById(DeadCharacterId);
        int deadMark = Mark();
        Check(dead.Get<int>("dead_bad") == 0 && !dead.Has("dead_bad"), "a dead character handle answers default/false");
        Check(Saw(deadMark, "Character.Get('dead_bad')") && Saw(deadMark, "the handle is empty or invalid"),
            "a dead character handle is refused with one line");
        Province noProvince = default;
        int provinceMark = Mark();
        noProvince.Set("bad", 1);
        Check(Saw(provinceMark, "Province.Set('bad')") && Saw(provinceMark, "the handle is empty or invalid"),
            "an empty province handle is refused with one line");
        Title noTitle = default;
        int titleMark = Mark();
        Check(noTitle.Get<int>("bad") == 0 && !noTitle.Has("bad"), "an empty title handle answers default/false");
        Check(Saw(titleMark, "Title.Get('bad')") && Saw(titleMark, "the handle is empty or invalid"),
            "an empty title handle is refused with one line");
        Ck2NetRuntime.EndMod();
    }

    private static void CheckCollections()
    {
        Ck2NetRuntime.BeginMod("moda");
        Character c42 = Characters.ById(CharacterId42);
        Character c43 = Characters.ById(CharacterId43);
        Character empty = default;
        c42.Set("visits", 5);
        c43.Set("visits", 0);
        var ordered = new List<Character> { c43, empty, c42 };
        List<int> values = ordered.GetAll<int>("visits").ToList();
        Check(values.Count == 2 && values[0] == 0 && values[1] == 5,
            "GetAll walks the collection in its order, skips missing and empty handles, and keeps a stored 0");
        var pairs = ordered.GetAllWithEntities<int>("visits").ToList();
        Check(pairs.Count == 2 && pairs[0].Entity.Id == CharacterId43 && pairs[0].Value == 0 &&
              pairs[1].Entity.Id == CharacterId42 && pairs[1].Value == 5,
            "GetAllWithEntities pairs each value with its entity in collection order");
        Check(ordered.GetAll<int>("no_such_key").Count() == 0,
            "GetAll skips every entity without a value for the key");
        int nullCollectionMark = Mark();
        List<int> nullValues = ((IEnumerable<Character>)null!).GetAll<int>("visits").ToList();
        List<(Character Entity, int Value)> nullPairs =
            ((IEnumerable<Character>)null!).GetAllWithEntities<int>("visits").ToList();
        Check(nullValues.Count == 0 && nullPairs.Count == 0 &&
              Saw(nullCollectionMark, "Character.GetAll('visits') refused: the collection is null") &&
              Saw(nullCollectionMark, "Character.GetAllWithEntities('visits') refused: the collection is null"),
            "a null collection fails closed with one line and an empty snapshot");

        Province p1 = Ck2NetRuntime.ProvinceFromId(1);
        Province p2 = Ck2NetRuntime.ProvinceFromId(2);
        var provinces = new List<Province> { p2, p1 };
        List<int> taxes = provinces.GetAll<int>("tax").ToList();
        var provincePairs = provinces.GetAllWithEntities<int>("tax").ToList();
        Check(taxes.Count == 2 && taxes[0] == 0 && taxes[1] == 12 &&
              provincePairs.Count == 2 && provincePairs[0].Entity.Id == 2 && provincePairs[1].Entity.Id == 1,
            "province GetAll/GetAllWithEntities walk the collection order");

        Title t0 = Title.Get(0);
        Title t5 = Title.Get(5);
        var titles = new List<Title> { t5, t0 };
        List<string> holders = titles.GetAll<string>("holder").ToList();
        var titlePairs = titles.GetAllWithEntities<string>("holder").ToList();
        Check(holders.Count == 2 && holders[0] == "beta" && holders[1] == "alpha" &&
              titlePairs.Count == 2 && titlePairs[0].Entity.Id == 5 && titlePairs[1].Entity.Id == 0,
            "title GetAll/GetAllWithEntities walk the collection order");

        int logMark = Mark();
        IEnumerable<int> snapshot = ordered.GetAll<int>("visits");
        CoSave.Clear();
        List<int> afterClear = snapshot.ToList();
        Check(afterClear.Count == 2 && afterClear[0] == 0 && afterClear[1] == 5 &&
              CountSince(logMark, "co-save:") == 0,
            "GetAll returns a materialised snapshot that never touches the store again");
        Ck2NetRuntime.EndMod();
    }

    private static void CheckWorldFastPath()
    {
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("moda");
        Character c42 = Characters.ById(CharacterId42);
        Character c43 = Characters.ById(CharacterId43);
        c42.Set("visits", 5);
        c43.Set("visits", 0);

        int byIdBefore = Volatile.Read(ref _characterByIdCalls);
        int worldBefore = Volatile.Read(ref _worldSourceCalls);
        int enumerateBefore = Volatile.Read(ref _fakeWorldEnumerations);
        List<int> values = new FakeWorldCharacters().GetAll<int>("visits").ToList();
        Check(values.Count == 2 && values[0] == 5 && values[1] == 0,
            "the world fast path returns the stored ids in ascending order");
        Check(Volatile.Read(ref _fakeWorldEnumerations) == enumerateBefore,
            "the world fast path never enumerates the world");
        Check(Volatile.Read(ref _characterByIdCalls) - byIdBefore == 2,
            "the world fast path resolves only the two stored ids");
        Check(Volatile.Read(ref _worldSourceCalls) == worldBefore,
            "the world fast path performs no world source scan");

        int pairByIdBefore = Volatile.Read(ref _characterByIdCalls);
        var pairs = new FakeWorldCharacters().GetAllWithEntities<int>("visits").ToList();
        Check(pairs.Count == 2 && pairs[0].Entity.Id == CharacterId42 && pairs[0].Value == 5 &&
              pairs[1].Entity.Id == CharacterId43 && pairs[1].Value == 0 &&
              Volatile.Read(ref _characterByIdCalls) - pairByIdBefore == 2,
            "the world pair fast path resolves only the stored ids and pairs the handle with the value");

        Check(new FakeWorldCharacters().GetAll<int>("no_such_key").Count() == 0,
            "the world fast path answers empty for a key no entity holds");
        Ck2NetRuntime.EndMod();
    }

    private static string WritePlainSave(string path, string checksumHex)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path) ?? ".");
        string text = "CK2txt\n\tplayer=\n\t{\n\t\tid=7\n\t\ttype=66\n\t}\n" +
            "checksum=\"" + checksumHex + "\"";
        File.WriteAllText(path, text, new UTF8Encoding(false));
        return path;
    }

    private static BagState MakeState()
    {
        var state = new BagState
        {
            Name = "Ada",
            Count = 3,
            Flag = true,
            Ignored = "changed",
            Tags = new List<string> { "one", "two" },
            Extra = new Dictionary<string, int> { ["x"] = 1, ["y"] = 2 },
            Numbers = new[] { 7, 8, 9 },
            Nested = new BagNested { Tag = null, Value = 9000000000L },
        };
        return state;
    }

    private static void CheckSerializationAndErrors(string tempRoot)
    {
        CoSave.Clear();
        string folder = NewFolder(tempRoot, "serial");
        string savePath = WritePlainSave(Path.Combine(folder, "save games", "Probe.ck2"),
            "0123456789abcdef0123456789abcdef");
        string cosavePath = CoSave.CosavePath(savePath);
        Check(cosavePath == savePath + ".cosave", "cosavePath is the absolute save path plus .cosave");

        Ck2NetRuntime.BeginMod("sr");
        Net.Set("number", 7);
        Net.Set<string?>("nothing", null);
        Net.Set("state", MakeState());
        Character c42 = Characters.ById(CharacterId42);
        c42.Set("visits", 5);
        Province p1 = Ck2NetRuntime.ProvinceFromId(1);
        p1.Set("tax", 12);
        Title t0 = Title.Get(0);
        t0.Set("holder", "alpha");

        int saveMark = Mark();
        CoSave.Save(savePath, 0, false, false);
        Check(File.Exists(cosavePath) && !File.Exists(cosavePath + ".tmp"),
            "save writes the .cosave beside the save and leaves no .tmp");
        Check(CountSince(saveMark, "co-save: wrote '") == 1 &&
              SawAtLevel(saveMark, "co-save: wrote '", Ck2NetRuntime.LogLevelInfo) &&
              !SawAtLevel(saveMark, "co-save: wrote '", Ck2NetRuntime.LogLevelWarning) &&
              Saw(saveMark, $"co-save: wrote '{cosavePath}' ({new FileInfo(cosavePath).Length.ToString(CultureInfo.InvariantCulture)} bytes)"),
            "a successful save logs one write line at info level with the absolute path and byte count");
        using (JsonDocument document = JsonDocument.Parse(File.ReadAllText(cosavePath)))
        {
            JsonElement root = document.RootElement;
            JsonElement identity = root.GetProperty("identity");
            JsonElement mod = root.GetProperty("mods").GetProperty("sr");
            Check(root.GetProperty("format").GetInt32() == 1,
                "the document carries format 1");
            Check(identity.GetProperty("scheme").GetString() == "payload-checksum" &&
                  identity.GetProperty("checksum").GetString() == "0123456789abcdef0123456789abcdef" &&
                  identity.GetProperty("saveName").GetString() == "Probe.ck2" &&
                  identity.GetProperty("saveSize").GetInt64() == new FileInfo(savePath).Length,
                "the identity records scheme, checksum, saveName and saveSize");
            JsonElement number = mod.GetProperty("global").GetProperty("number");
            Check(number.GetProperty("type").GetString() == "System.Int32" &&
                  number.GetProperty("value").GetInt32() == 7,
                "a global value record holds the declared type name and raw JSON value");
            Check(mod.GetProperty("entities").GetProperty("character").GetProperty("42")
                      .GetProperty("visits").GetProperty("value").GetInt32() == 5,
                "an entity value record sits under entities.character.<id>.<key>");
            Check(mod.GetProperty("entities").GetProperty("province").GetProperty("1")
                      .GetProperty("tax").GetProperty("value").GetInt32() == 12,
                "a province value record is present");
            Check(mod.GetProperty("entities").GetProperty("title").GetProperty("0")
                      .GetProperty("holder").GetProperty("value").GetString() == "alpha",
                "a title id 0 value record is present");
        }

        CoSave.Clear();
        CoSave.LoadBegin(savePath);
        Ck2NetRuntime.BeginMod("sr");
        Check(Net.Get<int>("number") == 0, "LoadBegin clears the store before the file is read");
        CoSave.LoadEnd(savePath, false);
        Check(Net.Get<int>("number") == 7,
            "loading the co-save restores a global value");
        Check(Net.Has("nothing") && Net.TryGet<string?>("nothing", out string? nothing) && nothing is null,
            "a stored null survives save and load");
        BagState? loaded = Net.Get<BagState>("state");
        Check(loaded is not null && loaded.Name == "Ada" && loaded.Count == 3 && loaded.Flag &&
              loaded.Ignored == "default" &&
              loaded.Tags.Count == 2 && loaded.Tags[1] == "two" &&
              loaded.Extra["y"] == 2 &&
              loaded.Numbers is not null && loaded.Numbers.Length == 3 && loaded.Numbers[2] == 9 &&
              loaded.Nested is not null && loaded.Nested.Tag is null && loaded.Nested.Value == 9000000000L,
            "public properties, public fields, nested objects, lists and dictionaries round-trip; [JsonIgnore] is honoured");
        Check(c42.Get<int>("visits") == 5 && p1.Get<int>("tax") == 12 && t0.Get<string>("holder") == "alpha",
            "loading restores character, province and title values through the extensions");

        // A type that cannot be serialized is omitted with one line; the rest of the file is written.
        CoSave.Clear();
        string badFolder = NewFolder(tempRoot, "badserial");
        string badSave = WritePlainSave(Path.Combine(badFolder, "BadSave.ck2"),
            "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
        Ck2NetRuntime.BeginMod("sr");
        var cyclic = new CycleNode();
        cyclic.Self = cyclic;
        Net.Set("cyclic", cyclic);
        Net.Set("kept", 11);
        int badMark = Mark();
        CoSave.Save(badSave, 0, false, false);
        string? serialError = FirstLineSince(badMark, "could not serialize:");
        Check(serialError.Contains("co-save: mod 'sr' key 'cyclic' (type '") &&
              serialError.Contains("could not serialize:"),
            "a serialization failure logs one line naming mod, key and type");
        Check(ReferenceEquals(Net.Get<CycleNode>("cyclic"), cyclic),
            "a serialization failure leaves the in-memory entry untouched");
        using (JsonDocument badDocument = JsonDocument.Parse(File.ReadAllText(CoSave.CosavePath(badSave))))
        {
            JsonElement global = badDocument.RootElement.GetProperty("mods").GetProperty("sr").GetProperty("global");
            Check(!global.TryGetProperty("cyclic", out _) &&
                  global.GetProperty("kept").GetProperty("value").GetInt32() == 11,
                "the unserializable value is omitted and the rest of the file is written");
        }

        // A blob that no longer deserializes as T answers default with one line and keeps its raw value.
        CoSave.Clear();
        string staleFolder = NewFolder(tempRoot, "staledata");
        string staleSave = WritePlainSave(Path.Combine(staleFolder, "Stale.ck2"),
            "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
        long staleSize = new FileInfo(staleSave).Length;
        string staleJson =
            "{\"format\":1,\"identity\":{\"scheme\":\"payload-checksum\"," +
            "\"checksum\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\",\"saveName\":\"Stale.ck2\"," +
            "\"saveSize\":" + staleSize.ToString(CultureInfo.InvariantCulture) + "},\"mods\":{\"sr\":{" +
            "\"global\":{\"obj\":{\"type\":\"MyMod.State\",\"value\":{\"gold\": 12, \"tag\": null}}," +
            "\"ghost\":{\"type\":\"System.Int32\",\"value\":99}}," +
            "\"entities\":{}},\"ghostmod\":{\"global\":{\"keep\":{\"type\":\"X\",\"value\":[1,2]}}," +
            "\"entities\":{\"character\":{\"44\":{\"visits\":{\"type\":\"System.Int32\",\"value\":3}}}}}}}";
        File.WriteAllText(CoSave.CosavePath(staleSave), staleJson, new UTF8Encoding(false));
        CoSave.LoadBegin(staleSave);
        CoSave.LoadEnd(staleSave, false);
        Ck2NetRuntime.BeginMod("sr");
        int staleMark = Mark();
        Check(Net.Get<int>("obj") == 0, "a blob that does not deserialize as T answers default");
        string? staleError = FirstLineSince(staleMark, "could not deserialize:");
        Check(staleError.Contains("co-save: mod 'sr' key 'obj' as 'System.Int32': could not deserialize:"),
            "a deserialization failure logs one line naming mod, key and T");
        Check(Net.Has("obj"), "Has still answers true for an unreadable blob");
        Check(Net.Get<int>("obj") == 0 && CountSince(staleMark, "could not deserialize:") == 1,
            "the unreadable entry answers default on later calls without repeating the line");
        Check(Net.Get<int>("ghost") == 99, "an unread entry beside it still loads");
        CoSave.Save(staleSave, 0, false, false);
        using (JsonDocument keptDocument = JsonDocument.Parse(File.ReadAllText(CoSave.CosavePath(staleSave))))
        {
            JsonElement mods = keptDocument.RootElement.GetProperty("mods");
            JsonElement objValue = mods.GetProperty("sr").GetProperty("global").GetProperty("obj")
                .GetProperty("value");
            Check(objValue.GetProperty("gold").GetInt32() == 12 &&
                  objValue.GetProperty("tag").ValueKind == JsonValueKind.Null,
                "the unreadable blob is written back verbatim at the next save");
            Check(mods.GetProperty("ghostmod").GetProperty("global").GetProperty("keep")
                      .GetProperty("value").GetArrayLength() == 2,
                "an unknown mod section is preserved across load and save");
        }

        // A live value read as another T gets one conversion attempt; a failed one leaves the entry unchanged.
        Ck2NetRuntime.BeginMod("sr");
        Net.Set("convert", 7);
        Check(Net.Get<long>("convert") == 7L, "a live int read as long converts through the serializer");
        int convertMark = Mark();
        Check(Net.Get<string>("convert") is null, "an impossible conversion answers default");
        Check(Saw(convertMark, "co-save: mod 'sr' key 'convert' as 'System.String': could not deserialize:"),
            "a failed conversion logs one line naming mod, key and T");
        Check(Net.Get<long>("convert") == 7L, "a failed conversion leaves the entry unchanged");

        // Dead character ids loaded from the file are kept; the world fast path resolves the live ones only.
        Ck2NetRuntime.BeginMod("ghostmod");
        int ghostByIdBefore = Volatile.Read(ref _characterByIdCalls);
        List<int> worldValues = new FakeWorldCharacters().GetAll<int>("visits").ToList();
        Check(worldValues.Count == 0 && Volatile.Read(ref _characterByIdCalls) - ghostByIdBefore == 1,
            "the world fast path resolves a loaded dead character id and skips it");
        Ck2NetRuntime.EndMod();
    }

    private static uint Crc32(byte[] data)
    {
        uint crc = 0xFFFFFFFFu;
        foreach (byte value in data)
        {
            crc ^= value;
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc & 1) != 0 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
        return crc ^ 0xFFFFFFFFu;
    }

    private static byte[] DeflateRaw(byte[] data)
    {
        using var output = new MemoryStream();
        using (var deflate = new DeflateStream(output, CompressionLevel.Optimal, leaveOpen: true))
            deflate.Write(data, 0, data.Length);
        return output.ToArray();
    }

    private static void WriteUInt16(Stream stream, ushort value)
    {
        stream.WriteByte((byte)(value & 0xFF));
        stream.WriteByte((byte)(value >> 8));
    }

    private static void WriteUInt32(Stream stream, uint value)
    {
        stream.WriteByte((byte)(value & 0xFF));
        stream.WriteByte((byte)((value >> 8) & 0xFF));
        stream.WriteByte((byte)((value >> 16) & 0xFF));
        stream.WriteByte((byte)((value >> 24) & 0xFF));
    }

    private static byte[] BuildZip(params (string Name, byte[] Payload, bool Deflate)[] entries)
    {
        using var stream = new MemoryStream();
        var central = new List<(string Name, byte[] Bytes, uint Crc, uint Compressed, uint Size, int Method, int Offset)>();
        foreach ((string name, byte[] payload, bool deflate) in entries)
        {
            byte[] bytes = Encoding.UTF8.GetBytes(name);
            byte[] data = deflate ? DeflateRaw(payload) : payload;
            int method = deflate ? 8 : 0;
            uint crc = Crc32(payload);
            int offset = (int)stream.Position;
            WriteUInt32(stream, 0x04034b50);
            WriteUInt16(stream, 20);
            WriteUInt16(stream, 0);
            WriteUInt16(stream, (ushort)method);
            WriteUInt16(stream, 0);
            WriteUInt16(stream, 0);
            WriteUInt32(stream, crc);
            WriteUInt32(stream, (uint)data.Length);
            WriteUInt32(stream, (uint)payload.Length);
            WriteUInt16(stream, (ushort)bytes.Length);
            WriteUInt16(stream, 0);
            stream.Write(bytes, 0, bytes.Length);
            stream.Write(data, 0, data.Length);
            central.Add((name, bytes, crc, (uint)data.Length, (uint)payload.Length, method, offset));
        }
        int directoryOffset = (int)stream.Position;
        foreach (var entry in central)
        {
            WriteUInt32(stream, 0x02014b50);
            WriteUInt16(stream, 20);
            WriteUInt16(stream, 20);
            WriteUInt16(stream, 0);
            WriteUInt16(stream, (ushort)entry.Method);
            WriteUInt16(stream, 0);
            WriteUInt16(stream, 0);
            WriteUInt32(stream, entry.Crc);
            WriteUInt32(stream, entry.Compressed);
            WriteUInt32(stream, entry.Size);
            WriteUInt16(stream, (ushort)entry.Bytes.Length);
            WriteUInt16(stream, 0);
            WriteUInt16(stream, 0);
            WriteUInt16(stream, 0);
            WriteUInt16(stream, 0);
            WriteUInt32(stream, 0);
            WriteUInt32(stream, (uint)entry.Offset);
            stream.Write(entry.Bytes, 0, entry.Bytes.Length);
        }
        int directorySize = (int)stream.Position - directoryOffset;
        WriteUInt32(stream, 0x06054b50);
        WriteUInt16(stream, 0);
        WriteUInt16(stream, 0);
        WriteUInt16(stream, (ushort)central.Count);
        WriteUInt16(stream, (ushort)central.Count);
        WriteUInt32(stream, (uint)directorySize);
        WriteUInt32(stream, (uint)directoryOffset);
        WriteUInt16(stream, 0);
        return stream.ToArray();
    }

    private static byte[] Ascii(string text) => Encoding.ASCII.GetBytes(text);

    private static void CheckIdentity(string tempRoot)
    {
        string folder = NewFolder(tempRoot, "identity");
        const string payloadChecksum = "abcdef0123456789abcdef0123456789";
        string zipSave = Path.Combine(folder, "ZipProbe.ck2");
        byte[] payload = Ascii("CK2bin\n" + new string('x', 200) + "\nchecksum=\"" + payloadChecksum + "\"");
        byte[] meta = Ascii("meta\nchecksum=\"11111111111111111111111111111111\"");
        File.WriteAllBytes(zipSave, BuildZip(
            ("ZipProbe.ck2", payload, true),
            ("meta", meta, true)));
        SaveIdentity? zipIdentity = CoSave.ComputeIdentity(zipSave, out string? zipProblem);
        Check(zipIdentity is not null && zipIdentity.Scheme == "payload-checksum" &&
              zipIdentity.Checksum == payloadChecksum && zipIdentity.SaveName == "ZipProbe.ck2" &&
              zipIdentity.SaveSize == new FileInfo(zipSave).Length,
            $"a deflated ZIP save takes the payload entry's checksum tag (problem: {zipProblem ?? "none"})");

        // The same ZIP loaded and saved end to end.
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("zipmod");
        Net.Set("counter", 4);
        CoSave.Save(zipSave, 0, false, false);
        using (JsonDocument zipDocument = JsonDocument.Parse(File.ReadAllText(CoSave.CosavePath(zipSave))))
        {
            Check(zipDocument.RootElement.GetProperty("identity").GetProperty("checksum").GetString() == payloadChecksum,
                "saving beside a ZIP save records the payload checksum");
        }
        CoSave.Clear();
        CoSave.LoadBegin(zipSave);
        CoSave.LoadEnd(zipSave, false);
        Ck2NetRuntime.BeginMod("zipmod");
        Check(Net.Get<int>("counter") == 4, "a ZIP save's co-save round-trips");
        Ck2NetRuntime.EndMod();

        // ZIP with no checksum tag in the payload tail falls back to the central-directory CRC32 and size.
        string fallbackSave = Path.Combine(folder, "Fallback.ck2");
        File.WriteAllBytes(fallbackSave, BuildZip(
            ("Fallback.ck2", Ascii("123456789"), true),
            ("meta", Ascii("meta"), false)));
        SaveIdentity? fallback = CoSave.ComputeIdentity(fallbackSave, out string? fallbackProblem);
        Check(fallback is not null && fallback.Scheme == "zip-crc32-size" &&
              fallback.Checksum == "cbf43926:9",
            $"a ZIP payload without a checksum tag falls back to crc32:size (got {fallback?.Scheme} {fallback?.Checksum}, problem: {fallbackProblem ?? "none"})");

        string storedSave = Path.Combine(folder, "Stored.ck2");
        File.WriteAllBytes(storedSave, BuildZip(("Stored.ck2", Ascii("123456789"), false)));
        SaveIdentity? storedIdentity = CoSave.ComputeIdentity(storedSave, out _);
        Check(storedIdentity is not null && storedIdentity.Scheme == "zip-crc32-size" &&
              storedIdentity.Checksum == "cbf43926:9",
            "a stored ZIP payload uses the same crc32:size fallback");

        // Plain save identity: lowercase normalisation, and no tag refuses.
        string upperSave = WritePlainSave(Path.Combine(folder, "Upper.ck2"),
            "ABCDEF0123456789ABCDEF0123456789");
        SaveIdentity? upper = CoSave.ComputeIdentity(upperSave, out _);
        Check(upper is not null && upper.Scheme == "payload-checksum" &&
              upper.Checksum == "abcdef0123456789abcdef0123456789",
            "a plain save's checksum tag is normalised to lowercase");

        string noTag = Path.Combine(folder, "NoTag.ck2");
        File.WriteAllText(noTag, "CK2txt\nno checksum here\n");
        Check(CoSave.ComputeIdentity(noTag, out string? noTagProblem) is null &&
              (noTagProblem ?? string.Empty).Contains("checksum"),
            "a plain save without a checksum tag has no identity");
        Check(CoSave.ComputeIdentity(Path.Combine(folder, "missing.ck2"), out string? missingProblem) is null &&
              !string.IsNullOrEmpty(missingProblem),
            "a missing save file has no identity");
    }

    private static void CheckMismatchTable(string tempRoot)
    {
        string folder = NewFolder(tempRoot, "mismatch");
        const string checksumA = "11111111111111111111111111111111";
        const string checksumB = "22222222222222222222222222222222";
        string saveA = WritePlainSave(Path.Combine(folder, "Probe.ck2"), checksumA);
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("mm");
        Net.Set("value", 33);
        CoSave.Save(saveA, 0, false, false);
        byte[] cosaveBefore = File.ReadAllBytes(CoSave.CosavePath(saveA));

        // Same save and cosave: attach.
        CoSave.Clear();
        CoSave.LoadBegin(saveA);
        CoSave.LoadEnd(saveA, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 33, "a matching save checksum attaches the co-save");
        Ck2NetRuntime.EndMod();

        // A changed save file (different checksum) refuses and leaves the file untouched.
        WritePlainSave(saveA, checksumB);
        CoSave.Clear();
        CoSave.LoadBegin(saveA);
        int conflictMark = Mark();
        CoSave.LoadEnd(saveA, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 0, "a checksum mismatch leaves the store empty");
        Check(Saw(conflictMark, "co-save refused: checksum " + checksumA + " != " + checksumB),
            "a checksum mismatch logs one refusal line naming both checksums");
        Check(File.ReadAllBytes(CoSave.CosavePath(saveA)).AsSpan().SequenceEqual(cosaveBefore),
            "a refused co-save leaves the file untouched");
        Ck2NetRuntime.EndMod();

        // A renamed copy with the same checksum attaches with a warning.
        string renamed = WritePlainSave(Path.Combine(folder, "Renamed.ck2"), checksumA);
        File.Copy(CoSave.CosavePath(saveA), CoSave.CosavePath(renamed), true);
        CoSave.Clear();
        CoSave.LoadBegin(renamed);
        int renameMark = Mark();
        CoSave.LoadEnd(renamed, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 33, "a renamed save with the same checksum attaches the co-save");
        Check(Saw(renameMark, "co-save: was written for Probe.ck2, loading Renamed.ck2"),
            "a renamed save logs one rename warning");
        Ck2NetRuntime.EndMod();

        // Missing co-save warning.
        string missing = WritePlainSave(Path.Combine(folder, "Missing.ck2"), checksumA);
        CoSave.Clear();
        CoSave.LoadBegin(missing);
        int missingMark = Mark();
        CoSave.LoadEnd(missing, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 0, "a missing co-save leaves the store empty");
        Check(SawAtLevel(missingMark, "co-save: no co-save beside Missing.ck2",
                  Ck2NetRuntime.LogLevelWarning),
            "a missing co-save logs one warning line");
        Ck2NetRuntime.EndMod();

        // Unreadable file, newer format, wrong shape.
        string unreadable = WritePlainSave(Path.Combine(folder, "Unreadable.ck2"), checksumA);
        File.WriteAllText(CoSave.CosavePath(unreadable), "not json at all", new UTF8Encoding(false));
        CoSave.Clear();
        CoSave.LoadBegin(unreadable);
        int unreadableMark = Mark();
        CoSave.LoadEnd(unreadable, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 0 && Saw(unreadableMark, "co-save: Unreadable.ck2.cosave is unreadable:"),
            "an unreadable co-save leaves the store empty with one line");
        Ck2NetRuntime.EndMod();

        string newer = WritePlainSave(Path.Combine(folder, "Newer.ck2"), checksumA);
        long newerSize = new FileInfo(newer).Length;
        File.WriteAllText(CoSave.CosavePath(newer),
            "{\"format\":2,\"identity\":{\"scheme\":\"payload-checksum\",\"checksum\":\"" + checksumA +
            "\",\"saveName\":\"Newer.ck2\",\"saveSize\":" + newerSize.ToString(CultureInfo.InvariantCulture) +
            "},\"mods\":{\"mm\":{\"global\":{\"value\":{\"type\":\"System.Int32\",\"value\":5}}}}}",
            new UTF8Encoding(false));
        CoSave.Clear();
        CoSave.LoadBegin(newer);
        int newerMark = Mark();
        CoSave.LoadEnd(newer, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 0 && Saw(newerMark, "co-save refused: format 2 is newer than this build (1)"),
            "a newer format is refused with one line and an empty store");
        Ck2NetRuntime.EndMod();

        string shape = WritePlainSave(Path.Combine(folder, "Shape.ck2"), checksumA);
        long shapeSize = new FileInfo(shape).Length;
        File.WriteAllText(CoSave.CosavePath(shape),
            "{\"format\":1,\"identity\":{\"scheme\":\"payload-checksum\",\"checksum\":\"" + checksumA +
            "\",\"saveName\":\"Shape.ck2\",\"saveSize\":" + shapeSize.ToString(CultureInfo.InvariantCulture) +
            "},\"mods\":{\"mm\":{\"global\":{\"value\":{\"type\":\"System.Int32\"}}}}}",
            new UTF8Encoding(false));
        CoSave.Clear();
        CoSave.LoadBegin(shape);
        int shapeMark = Mark();
        CoSave.LoadEnd(shape, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 0 && Saw(shapeMark, "co-save: Shape.ck2.cosave is unreadable:"),
            "a wrong-shape value record is unreadable and attaches nothing");
        Ck2NetRuntime.EndMod();

        string noFormat = WritePlainSave(Path.Combine(folder, "NoFormat.ck2"), checksumA);
        File.WriteAllText(CoSave.CosavePath(noFormat),
            "{\"identity\":{\"scheme\":\"payload-checksum\",\"checksum\":\"" + checksumA +
            "\",\"saveName\":\"NoFormat.ck2\",\"saveSize\":1},\"mods\":{}}", new UTF8Encoding(false));
        CoSave.Clear();
        CoSave.LoadBegin(noFormat);
        int formatMark = Mark();
        CoSave.LoadEnd(noFormat, false);
        Check(Saw(formatMark, "co-save: NoFormat.ck2.cosave is unreadable:"),
            "a co-save with no format field is unreadable with one line");

        // A stale .tmp is deleted on load and the real file still attaches.
        string stale = WritePlainSave(Path.Combine(folder, "Stale.ck2"), checksumA);
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("mm");
        Net.Set("value", 44);
        CoSave.Save(stale, 0, false, false);
        File.WriteAllText(CoSave.CosavePath(stale) + ".tmp", "leftover", new UTF8Encoding(false));
        CoSave.Clear();
        CoSave.LoadBegin(stale);
        CoSave.LoadEnd(stale, false);
        Ck2NetRuntime.BeginMod("mm");
        Check(Net.Get<int>("value") == 44 && !File.Exists(CoSave.CosavePath(stale) + ".tmp"),
            "a stale .tmp is deleted on load and the real co-save attaches");
        Ck2NetRuntime.EndMod();

        // An unreadable save path logs one line at LoadBegin and leaves the store empty at LoadEnd.
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("mm");
        Net.Set("value", 1);
        string absent = Path.Combine(folder, "Absent.ck2");
        int absentMark = Mark();
        CoSave.LoadBegin(absent);
        Check(Saw(absentMark, "co-save: save 'Absent.ck2' unreadable:"),
            "an identity-unavailable save logs one line at LoadBegin");
        CoSave.LoadEnd(absent, false);
        Check(Net.Get<int>("value") == 0, "LoadEnd after an unavailable identity leaves the store empty");
        Ck2NetRuntime.EndMod();
    }

    private static void CheckAtomicAndRotation(string tempRoot)
    {
        string folder = NewFolder(tempRoot, "atomic");
        string savePath = WritePlainSave(Path.Combine(folder, "Atomic.ck2"),
            "33333333333333333333333333333333");
        string cosavePath = CoSave.CosavePath(savePath);
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("rot");
        Net.Set("value", 1);
        CoSave.Save(savePath, 0, false, false);
        byte[] before = File.ReadAllBytes(cosavePath);
        string tmpPath = cosavePath + ".tmp";
        Directory.CreateDirectory(tmpPath);
        Net.Set("value", 2);
        int failMark = Mark();
        CoSave.Save(savePath, 0, false, false);
        Check(SawAtLevel(failMark, "co-save: could not write '", Ck2NetRuntime.LogLevelWarning) &&
              Saw(failMark, "could not write") && !Saw(failMark, "co-save: wrote '"),
            "a failed write logs one warning line and no write line");
        Check(File.ReadAllBytes(cosavePath).AsSpan().SequenceEqual(before),
            "a failed write leaves the previous co-save intact");
        Directory.Delete(tmpPath);
        int retryMark = Mark();
        CoSave.Save(savePath, 0, false, false);
        Check(!File.Exists(tmpPath) && !File.ReadAllBytes(cosavePath).AsSpan().SequenceEqual(before) &&
              CountSince(retryMark, "co-save: wrote '") == 1,
            "a later write replaces the co-save, leaves no .tmp and logs one write line");

        // Autosave rotation: autosave -> oldautosave -> olderautosave, older deleted, then the new file.
        string rotFolder = NewFolder(tempRoot, "rotate");
        string autoSave = WritePlainSave(Path.Combine(rotFolder, "autosave.ck2"),
            "44444444444444444444444444444444");
        File.WriteAllText(autoSave + ".cosave", "A", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(rotFolder, "oldautosave.ck2.cosave"), "B", new UTF8Encoding(false));
        File.WriteAllText(Path.Combine(rotFolder, "olderautosave.ck2.cosave"), "C", new UTF8Encoding(false));
        CoSave.Save(autoSave, 0, false, autosave: true);
        Check(File.ReadAllText(Path.Combine(rotFolder, "olderautosave.ck2.cosave")) == "B",
            "auto-written autosave rotates oldautosave into olderautosave");
        Check(File.ReadAllText(Path.Combine(rotFolder, "oldautosave.ck2.cosave")) == "A",
            "auto-written autosave rotates autosave into oldautosave");
        Check(File.ReadAllText(autoSave + ".cosave").StartsWith("{\"format\":1", StringComparison.Ordinal),
            "auto-written autosave writes the new cosave after the rotation");

        // Only autosave present: it moves to oldautosave and no older file appears.
        string rotFolder2 = NewFolder(tempRoot, "rotate2");
        string autoSave2 = WritePlainSave(Path.Combine(rotFolder2, "autosave.ck2"),
            "55555555555555555555555555555555");
        File.WriteAllText(autoSave2 + ".cosave", "ONLY", new UTF8Encoding(false));
        CoSave.Save(autoSave2, 0, false, autosave: true);
        Check(File.ReadAllText(Path.Combine(rotFolder2, "oldautosave.ck2.cosave")) == "ONLY" &&
              !File.Exists(Path.Combine(rotFolder2, "olderautosave.ck2.cosave")),
            "with no oldautosave present only autosave moves to oldautosave");

        // Numbered autosaves have no rotation and leave the sibling chain untouched.
        string numberedFolder = Path.Combine(rotFolder2, "Autosaves");
        string numberedSave = WritePlainSave(Path.Combine(numberedFolder, "Autosave1.ck2"),
            "66666666666666666666666666666666");
        File.WriteAllText(Path.Combine(rotFolder2, "autosave.ck2.cosave"), "PARENT", new UTF8Encoding(false));
        byte[] parentOld = File.ReadAllBytes(Path.Combine(rotFolder2, "oldautosave.ck2.cosave"));
        CoSave.Save(numberedSave, 0, false, autosave: true);
        Check(File.ReadAllText(numberedSave + ".cosave").StartsWith("{\"format\":1", StringComparison.Ordinal) &&
              !File.Exists(Path.Combine(numberedFolder, "oldautosave.ck2.cosave")) &&
              File.ReadAllText(Path.Combine(rotFolder2, "autosave.ck2.cosave")) == "PARENT" &&
              File.ReadAllBytes(Path.Combine(rotFolder2, "oldautosave.ck2.cosave")).AsSpan().SequenceEqual(parentOld),
            "a numbered autosave writes its own cosave without rotating anything");

        // Four autosaves in a row, with the game's own .ck2 rotation mirrored alongside.
        string chainFolder = NewFolder(tempRoot, "rotate-chain");
        string chainAuto = Path.Combine(chainFolder, "autosave.ck2");
        string chainOld = Path.Combine(chainFolder, "oldautosave.ck2");
        string chainOlder = Path.Combine(chainFolder, "olderautosave.ck2");
        string[] checksums =
        {
            "11111111111111111111111111111111",
            "22222222222222222222222222222222",
            "33333333333333333333333333333333",
            "44444444444444444444444444444444",
        };
        void RotateGameSaves()
        {
            if (!File.Exists(chainAuto))
                return;
            if (File.Exists(chainOld))
            {
                if (File.Exists(chainOlder))
                    File.Delete(chainOlder);
                File.Move(chainOld, chainOlder, overwrite: true);
            }
            File.Move(chainAuto, chainOld, overwrite: true);
        }
        bool CosaveMatches(string savePath, string checksum, int value)
        {
            string text = File.ReadAllText(CoSave.CosavePath(savePath));
            return text.Contains("\"checksum\":\"" + checksum + "\"", StringComparison.Ordinal) &&
                   text.Contains("\"saveName\":\"autosave.ck2\"", StringComparison.Ordinal) &&
                   text.Contains("\"value\":" + value.ToString(CultureInfo.InvariantCulture) + "}",
                       StringComparison.Ordinal);
        }
        int chainMark = Mark();
        for (int generation = 1; generation <= 4; ++generation)
        {
            if (generation > 1)
                RotateGameSaves();
            WritePlainSave(chainAuto, checksums[generation - 1]);
            Net.Set("value", generation);
            CoSave.Save(chainAuto, 0, false, autosave: true);
            if (generation < 3)
                continue;
            Check(CosaveMatches(chainAuto, checksums[generation - 1], generation) &&
                  CosaveMatches(chainOld, checksums[generation - 2], generation - 1) &&
                  CosaveMatches(chainOlder, checksums[generation - 3], generation - 2) &&
                  CoSave.ComputeIdentity(chainAuto, out _)?.Checksum == checksums[generation - 1] &&
                  CoSave.ComputeIdentity(chainOld, out _)?.Checksum == checksums[generation - 2] &&
                  CoSave.ComputeIdentity(chainOlder, out _)?.Checksum == checksums[generation - 3],
                $"autosave {generation} leaves three cosaves whose identities and values match the rotated saves");
        }
        Check(CountSince(chainMark, "co-save: rotated 'autosave.ck2.cosave' -> 'oldautosave.ck2.cosave'") == 3 &&
              CountSince(chainMark, "co-save: rotated 'oldautosave.ck2.cosave' -> 'olderautosave.ck2.cosave'") == 2 &&
              CountSince(chainMark, "co-save: dropped 'olderautosave.ck2.cosave'") == 1 &&
              CountSince(chainMark, "co-save: wrote '") == 4 &&
              CountAtLevelSince(chainMark, "co-save: rotated '", Ck2NetRuntime.LogLevelInfo) == 5 &&
              CountAtLevelSince(chainMark, "co-save: dropped '", Ck2NetRuntime.LogLevelInfo) == 1 &&
              CountAtLevelSince(chainMark, "co-save: wrote '", Ck2NetRuntime.LogLevelInfo) == 4 &&
              CountAtLevelSince(chainMark, "co-save: rotated '", Ck2NetRuntime.LogLevelWarning) == 0 &&
              CountAtLevelSince(chainMark, "co-save: dropped '", Ck2NetRuntime.LogLevelWarning) == 0 &&
              CountAtLevelSince(chainMark, "co-save: wrote '", Ck2NetRuntime.LogLevelWarning) == 0,
            "each autosave rename, the oldest drop and each write logs one info line");
        Check(!File.ReadAllText(CoSave.CosavePath(chainAuto)).Contains(checksums[0], StringComparison.Ordinal) &&
              !File.ReadAllText(CoSave.CosavePath(chainOld)).Contains(checksums[0], StringComparison.Ordinal) &&
              !File.ReadAllText(CoSave.CosavePath(chainOlder)).Contains(checksums[0], StringComparison.Ordinal),
            "the fourth autosave drops the oldest cosave");
        CoSave.LoadBegin(chainOld);
        int chainLoadMark = Mark();
        CoSave.LoadEnd(chainOld, false);
        Check(Net.Get<int>("value") == 3 &&
              Saw(chainLoadMark, "co-save: was written for autosave.ck2, loading oldautosave.ck2"),
            "loading oldautosave attaches the rotated cosave by its checksum with the rename warning");
        CoSave.LoadBegin(chainOlder);
        CoSave.LoadEnd(chainOlder, false);
        Check(Net.Get<int>("value") == 2,
            "loading olderautosave attaches the twice-rotated cosave by its checksum");
        Ck2NetRuntime.EndMod();
    }

    private static void CheckIronmanAndLifecycle(string tempRoot)
    {
        string folder = NewFolder(tempRoot, "lifecycle");
        string savePath = WritePlainSave(Path.Combine(folder, "Iron.ck2"),
            "77777777777777777777777777777777");
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("life");
        Net.Set("counter", 8);

        int ironMark = Mark();
        CoSave.Save(savePath, 0, true, false);
        Check(!File.Exists(CoSave.CosavePath(savePath)) && !File.Exists(CoSave.CosavePath(savePath) + ".tmp"),
            "an ironman save writes no cosave and no temp");
        Check(SawAtLevel(ironMark, "ironman save", Ck2NetRuntime.LogLevelWarning) &&
              Saw(ironMark, "not written") && !Saw(ironMark, "co-save: wrote '"),
            "an ironman save logs one warning line and no write line");

        int skippedMark = Mark();
        CoSave.Save(savePath, 2, false, false);
        Check(!File.Exists(CoSave.CosavePath(savePath)) && !Saw(skippedMark, "co-save: wrote '"),
            "a Written event with a non-zero result writes nothing");
        int writeMark = Mark();
        CoSave.Save(savePath, 0, false, false);
        Check(File.Exists(CoSave.CosavePath(savePath)) &&
              CountSince(writeMark, "co-save: wrote '") == 1,
            "a successful save writes the cosave and logs one write line");

        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(savePath, true);
        Check(Net.Get<int>("counter") == 0, "an ironman load clears the store");
        int ironLoadMark = Mark();
        CoSave.LoadEnd(savePath, true);
        Check(Saw(ironLoadMark, "ironman load"), "an ironman load logs one line");

        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(savePath, false);
        Check(Net.Get<int>("counter") == 8, "a normal load attaches the value again");

        // Cloud / no-path LoadEnd clears the store silently.
        int cloudMark = Mark();
        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(null, false);
        Check(Net.Get<int>("counter") == 0 && !Saw(cloudMark, "refused") && !Saw(cloudMark, "no co-save beside"),
            "LoadEnd with no path clears the store without a refusal or missing warning");
        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(savePath, false);
        Check(Net.Get<int>("counter") == 8, "the attached value is back before a SessionReset");
        CoSave.Clear();
        Check(Net.Get<int>("counter") == 0, "Clear (SessionReset) drops every mod section");
        Ck2NetRuntime.EndMod();
    }

    private static void CheckThreadRules()
    {
        CoSave.Clear();
        Ck2NetRuntime.BeginMod("moda");
        Character c42 = Characters.ById(CharacterId42);
        c42.Set("visits", 5);
        Ck2NetRuntime.EndMod();

        int threadGlobal = -1;
        bool threadGlobalHas = false;
        int offThreadEntityValue = -1;
        bool offThreadEntityHas = true;
        int offThreadSnapshotCount = -1;
        int offThreadLogMark = Mark();
        Task work = Task.Run(() =>
        {
            Ck2NetRuntime.EnterCallerMod("threadmod");
            try
            {
                ICk2Net threadNet = Ck2NetRuntime.Registry;
                threadNet.Set("from_thread", 42);
                threadGlobal = threadNet.Get<int>("from_thread");
                threadGlobalHas = threadNet.Has("from_thread");
                Character entity = Characters.ById(CharacterId42);
                offThreadEntityValue = entity.Get<int>("visits");
                entity.Set("visits", 99);
                offThreadEntityHas = entity.Has("visits");
                offThreadSnapshotCount = new List<Character> { entity }.GetAll<int>("visits").Count();
                Ck2NetRuntime.ExitCallerMod(null);
                Ck2NetRuntime.EnterCallerMod("moda");
                entity.Set("visits", 99);
                Ck2NetRuntime.ExitCallerMod(null);
            }
            finally
            {
                Ck2NetRuntime.ExitCallerMod(null);
            }
        });
        work.Wait();
        Check(threadGlobal == 42 && threadGlobalHas,
            "global Get/Set work from a non-game thread under the ambient mod and the store lock");
        Check(offThreadEntityValue == 0 && !offThreadEntityHas && offThreadSnapshotCount == 0,
            "entity Get/Set/Has and GetAll fail closed off the game thread with default/false/empty");
        Check(Saw(offThreadLogMark, "Character.Get('visits') refused: not on the game thread") &&
              Saw(offThreadLogMark, "Character.Set('visits') refused: not on the game thread") &&
              Saw(offThreadLogMark, "Character.GetAll('visits') refused: not on the game thread"),
            "an off-thread entity call logs one line naming the call and kind");
        Ck2NetRuntime.BeginMod("moda");
        Check(c42.Get<int>("visits") == 5, "an off-thread entity Set on the game-thread-owned mod wrote nothing");
        Ck2NetRuntime.EndMod();
        Ck2NetRuntime.EnterCallerMod("threadmod");
        Check(Net.Get<int>("from_thread") == 42, "the non-game-thread global value persisted under its mod");
        Ck2NetRuntime.ExitCallerMod(null);
    }

}
