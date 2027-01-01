using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The dynamic-modifier surface harness: the declaration and its duplicate refusal, per-character presence with its co-save persistence, the per-character lambda evaluation (self-updating, a throwing slot contributes 0) and the invalidation call, over a stand-in host table and temp folders.</summary>
internal static unsafe class DynamicModifierSelfTest
{
    private const int CharacterId42 = 42;
    private const int CharacterId43 = 43;
    private const string ProviderId = "ck2net_custom_modifier";
    private const string StatKey = "cf_dyn_stat";
    private const string StateKey = "cf_dyn_state";
    private const string ThrowKey = "cf_dyn_throw";
    private const string SecondKey = "cf_dyn_second";
    private const string CollisionCustomKey = "cf_dyn_collision_custom";
    private const string CollisionDynamicKey = "cf_dyn_collision_dynamic";
    private const string MissingKey = "cf_dyn_never_declared";

    private const int SlotPrestige = 41;
    private const int SlotMartial = 85;
    private const int SlotDiplomacy = 87;
    private const int SlotLearning = 89;

    private static readonly nint[] CharacterPointers = { 0x100, 0x108 };
    private static readonly int[] CharacterIds = { CharacterId42, CharacterId43 };

    private static readonly List<string> Lines = new();
    private static readonly List<int> Levels = new();
    private static readonly List<string> DeclaredNames = new();
    private static readonly List<string> DeclaredKinds = new();
    private static readonly Dictionary<nint, int> Learning = new();

    private static int _failures;
    private static int _declaredContentCalls;
    private static int _providerCalls;
    private static string _providerId = string.Empty;
    private static int _invalidateCalls;
    private static nint _invalidateCharacter;
    private static int _addModifierCalls;
    private static int _hasModifierCalls;

    private static ICk2Net Net => Ck2NetRuntime.Registry;

    [StructLayout(LayoutKind.Sequential)]
    private struct DeclaredFieldWire
    {
        public nint Field;
        public int Type;
        public int Reserved;
        public long Integer;
        public nint Text;
        public nint Items;
        public int ItemCount;
        public int ItemsReserved;
    }

    private static int IdForPointer(nint pointer)
    {
        for (int index = 0; index < CharacterPointers.Length; ++index)
            if (CharacterPointers[index] == pointer)
                return CharacterIds[index];
        return 0;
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
    private static byte StandInIsValidScope(nint objectPointer, int kind) =>
        kind == 1 && IdForPointer(objectPointer) > 0 ? (byte)1 : (byte)0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInBaseRead(nint objectPointer, int entity, int member, int witness, long* outValue)
    {
        if (outValue != null)
            *outValue = 0;
        if (objectPointer == 0 || entity != 0)
            return entity != 0 ? -1 : 0;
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
    private static int StandInGetLearning(nint character) =>
        Learning.TryGetValue(character, out int value) ? value : 0;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInDeclareContent(nint kind, nint modId, nint name, int order, int hasOrder,
        nint fields, int fieldCount)
    {
        _declaredContentCalls += 1;
        DeclaredKinds.Add(Marshal.PtrToStringUTF8(kind) ?? string.Empty);
        DeclaredNames.Add(Marshal.PtrToStringUTF8(name) ?? string.Empty);
        _ = order;
        _ = hasOrder;
        _ = fields;
        _ = fieldCount;
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterModifierProvider(nint id, nint body, nint state)
    {
        _providerCalls += 1;
        _providerId = Marshal.PtrToStringUTF8(id) ?? string.Empty;
        return id != 0 && body != 0 && state != 0 ? (byte)1 : (byte)0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInInvalidateModifiers(nint character)
    {
        _invalidateCalls += 1;
        _invalidateCharacter = character;
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInHasModifier(nint character, nint name)
    {
        _hasModifierCalls += 1;
        return 0;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInAddModifier(nint character, nint name, int days, byte hidden)
    {
        _addModifierCalls += 1;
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

    private static int ProviderEntries()
    {
        int count = 0;
        foreach ((string ModId, string Id) pair in Ck2NetRuntime.ModifierProviders)
            if (string.Equals(pair.Id, ProviderId, StringComparison.Ordinal))
                ++count;
        return count;
    }

    /// <summary>Calls the provider body the host asks on recalculation for the character a pointer stands for; the stand-in table's id read answers the character id.</summary>
    private static IReadOnlyList<(string Name, ModifierBlock Block)> Contribute(Character character) =>
        ModifierSurface.Contribute(character);

    private static Character CharacterAt(int id) => Characters.ById(id);

    private static int SlotOf(IReadOnlyList<(string Name, ModifierBlock Block)> contributions, string name, int slot)
    {
        foreach ((string Name, ModifierBlock Block) in contributions)
            if (string.Equals(Name, name, StringComparison.Ordinal))
                return Block.GetMilli(slot);
        return int.MinValue;
    }

    private static bool HasName(IReadOnlyList<(string Name, ModifierBlock Block)> contributions, string name)
    {
        foreach ((string Name, ModifierBlock Block) in contributions)
            if (string.Equals(Name, name, StringComparison.Ordinal))
                return true;
        return false;
    }

    private static string WritePlainSave(string path, string checksumHex)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(path) ?? ".");
        string text = "CK2txt\n\tplayer=\n\t{\n\t\tid=7\n\t\ttype=66\n\t}\n" +
            "checksum=\"" + checksumHex + "\"";
        File.WriteAllText(path, text, new UTF8Encoding(false));
        return path;
    }

    public static int Run()
    {
        Console.WriteLine("\n[dynamic modifiers: declaration, presence, evaluation, persistence and provider]");
        _failures = 0;
        lock (Lines)
        {
            Lines.Clear();
            Levels.Clear();
        }
        DeclaredNames.Clear();
        DeclaredKinds.Clear();
        Learning.Clear();
        Learning[CharacterPointers[0]] = 6;
        Learning[CharacterPointers[1]] = 4;
        _declaredContentCalls = 0;
        _providerCalls = 0;
        _providerId = string.Empty;
        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        _addModifierCalls = 0;
        _hasModifierCalls = 0;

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
            "ck2net-dynamicmod-" + Environment.ProcessId.ToString(CultureInfo.InvariantCulture));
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
                GetLearning = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetLearning,
                CharacterById = (delegate* unmanaged[Cdecl]<int, nint*, int>)&StandInCharacterById,
                DeclareContent =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, int, int, nint, int, int>)&StandInDeclareContent,
                RegisterModifierProvider =
                    (delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&StandInRegisterModifierProvider,
                InvalidateModifiers =
                    (delegate* unmanaged[Cdecl]<nint, byte>)&StandInInvalidateModifiers,
                HasModifier = (delegate* unmanaged[Cdecl]<nint, nint, byte>)&StandInHasModifier,
                AddModifier = (delegate* unmanaged[Cdecl]<nint, nint, int, byte, byte>)&StandInAddModifier,
                SetGameThreadExecutor = (delegate* unmanaged[Cdecl]<nint, void>)&StandInSetGameThreadExecutor,
            };
            Ck2NetRuntime.FillUnsetTableWords(ref table);
            int bound = Ck2NetRuntime.Rebind((nint)(&table));
            Check(bound == Ck2NetRuntime.BindOk, $"the dynamic-modifier stand-in table binds (result {bound})");
            if (bound != Ck2NetRuntime.BindOk)
                return _failures;

            GameThreadDispatcher.Attach();
            Check(GameThreadDispatcher.IsGameThread, "the test thread is the attached game thread");

            CoSave.Clear();
            Ck2NetRuntime.EndMod();
            Ck2NetRuntime.ExitCallerMod(null);
            CheckBlockSurface();
            CheckDeclaration();
            CheckPresence();
            CheckEvaluation();
            CheckThrowingLambda();
            CheckPersistence(tempRoot);
            CheckLazyWarm();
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
            ? "dynamic-modifier self-test: ok"
            : "dynamic-modifier self-test: " + _failures + " failure(s)");
        return _failures;
    }

    private static void CheckBlockSurface()
    {
        const BindingFlags Flags = BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly;
        var blockProps = typeof(ModifierBlock).GetProperties(Flags)
            .Where(property => property.GetIndexParameters().Length == 0 &&
                               property.PropertyType == typeof(float))
            .Select(property => property.Name).OrderBy(name => name, StringComparer.Ordinal).ToList();
        PropertyInfo[] dynamicProps = typeof(DynamicModifierBlock).GetProperties(Flags);
        var dynamicNames = dynamicProps.Select(property => property.Name)
            .OrderBy(name => name, StringComparer.Ordinal).ToList();
        Check(DynamicModifierBlock.SlotCount == ModifierBlock.SlotCount &&
              DynamicModifierBlock.SlotCount == 191 && dynamicProps.Length == 191,
            "DynamicModifierBlock has the same 191 built-in slots as ModifierBlock: " +
            DynamicModifierBlock.SlotCount.ToString(CultureInfo.InvariantCulture) + " slot(s)");
        Check(dynamicProps.All(property => property.PropertyType == typeof(Func<Character, float>)),
            "every dynamic slot is a Func<Character, float> property");
        Check(dynamicNames.SequenceEqual(blockProps, StringComparer.Ordinal),
            "the dynamic slot names are the modifier vocabulary's slot names, in the same set");
        Check(typeof(DynamicModifierBlock).GetProperty("Martial")?.PropertyType ==
              typeof(Func<Character, float>),
            "DynamicModifierBlock.Martial is a Func<Character, float> slot");
        Check(typeof(Character).GetMethod("AddDynamicModifier") != null &&
              typeof(Character).GetMethod("RemoveDynamicModifier") != null &&
              typeof(Character).GetMethod("HasDynamicModifier") != null,
            "Character carries AddDynamicModifier, RemoveDynamicModifier and HasDynamicModifier");
        Check(typeof(Character).GetMethod("SetDynamicModifier") == null &&
              typeof(Character).GetMethod("ChangeDynamicModifier") == null,
            "a dynamic modifier has no value-editing member: no SetDynamicModifier or ChangeDynamicModifier exists");
    }

    private static void CheckDeclaration()
    {
        CoSave.Clear();

        bool nullThrew = false;
        try
        {
            Net.DynamicModifier(null!, b => { });
        }
        catch (ArgumentNullException)
        {
            nullThrew = true;
        }
        Check(nullThrew, "a null dynamic modifier key throws ArgumentNullException");

        bool blankThrew = false;
        try
        {
            Net.DynamicModifier("   ", b => { });
        }
        catch (ArgumentException)
        {
            blankThrew = true;
        }
        Check(blankThrew, "a blank dynamic modifier key throws ArgumentException");

        bool bodyThrew = false;
        try
        {
            Net.DynamicModifier("cf_dyn_no_body", null!);
        }
        catch (ArgumentNullException)
        {
            bodyThrew = true;
        }
        Check(bodyThrew, "a null dynamic modifier body throws ArgumentNullException");

        int mark = Mark();
        int contentBefore = _declaredContentCalls;
        Ck2NetRuntime.BeginMod("dynmoda");
        Net.DynamicModifier(StatKey, b =>
        {
            b.Martial = ch => ch.Id == CharacterId42 ? 2f : 5f;
            b.MonthlyCharacterPrestige = ch => 1.5f;
        });
        Net.DynamicModifier(StateKey, b =>
        {
            b.Learning = ch => ch.Learning * 0.5f;
        });
        Check(_declaredContentCalls == contentBefore,
            "net.DynamicModifier creates no engine definition (no content declaration was made)");
        Check(CountSince(mark, "ck2net:") == 0, "a dynamic modifier declaration logs nothing");

        // A body that throws rejects the Configure before the key is declared.
        bool threw = false;
        try
        {
            Net.DynamicModifier(ThrowKey, b =>
            {
                b.Martial = ch => 1f;
                throw new InvalidOperationException("declaration body");
            });
        }
        catch (InvalidOperationException)
        {
            threw = true;
        }
        Net.DynamicModifier(ThrowKey, b =>
        {
            b.Martial = ch => throw new InvalidOperationException("slot body");
            b.Diplomacy = ch => 1.25f;
        });
        Check(threw && CountSince(mark, "already declared") == 0,
            "a declaration body that throws leaves the key free: the same key then declares normally");

        // A second declaration of the same key on the same surface is refused with one warning line.
        mark = Mark();
        Net.DynamicModifier(StatKey, b => b.Martial = ch => 9f);
        Check(CountSince(mark, "already declared") == 1 &&
              CountAtLevelSince(mark, "already declared", Ck2NetRuntime.LogLevelWarning) == 1 &&
              CountSince(mark, StatKey) == 1,
            "a duplicate dynamic declaration is refused with one warning line and declares nothing: " +
            FirstLineSince(mark, "already declared"));
        Check(FirstLineSince(mark, "already declared").Contains("mod 'dynmoda'"),
            "the duplicate refusal names the mod that declared the key");

        // One key is one surface: a key declared as a dynamic modifier cannot be declared as a
        // custom one (and the other way round).
        Net.DynamicModifier(CollisionDynamicKey, b => b.Martial = ch => 1f);
        mark = Mark();
        int contentAtCollision = _declaredContentCalls;
        Net.CustomModifier(CollisionDynamicKey, b => b.Martial = 1);
        Check(CountSince(mark, "already declared as a dynamic modifier") == 1 &&
              _declaredContentCalls == contentAtCollision &&
              FirstLineSince(mark, "already declared as a dynamic modifier").Contains("mod 'dynmoda'"),
            "a dynamic key declared as a custom modifier is refused with one line and declares no definition: " +
            FirstLineSince(mark, "already declared as a dynamic modifier"));
        Net.CustomModifier(CollisionCustomKey, b => b.Martial = 1);
        mark = Mark();
        Net.DynamicModifier(CollisionCustomKey, b => b.Martial = ch => 1f);
        Check(CountSince(mark, "already declared as a custom modifier") == 1 &&
              FirstLineSince(mark, "already declared as a custom modifier").Contains(CollisionCustomKey),
            "a custom key declared as a dynamic modifier is refused with one line: " +
            FirstLineSince(mark, "already declared as a custom modifier"));

        Ck2NetRuntime.ApplyPending();
        Check(ProviderEntries() == 1 && (_providerId.Length == 0 || _providerId == ProviderId) &&
              _providerCalls <= 1,
            "the one internal modifier provider is registered once for the process under its id (" +
            ProviderId + ")");
        Ck2NetRuntime.EndMod();

        // Another mod declares a key of its own; a key dynmoda declared (dynamic or custom) is refused.
        Ck2NetRuntime.BeginMod("dynmodb");
        Net.DynamicModifier(SecondKey, b => b.Intrigue = ch => 3f);
        mark = Mark();
        Net.DynamicModifier(StatKey, b => b.Martial = ch => 9f);
        Check(CountSince(mark, "already declared") == 1 &&
              FirstLineSince(mark, "already declared").Contains("mod 'dynmoda'"),
            "a key another mod declared is refused with one line naming its declaring mod");
        mark = Mark();
        Net.DynamicModifier(CollisionCustomKey, b => b.Martial = ch => 1f);
        Check(CountSince(mark, "already declared as a custom modifier") == 1,
            "a key another mod declared as a custom modifier is refused across surfaces");
        Ck2NetRuntime.ApplyPending();
        Check(ProviderEntries() == 1 && _providerCalls <= 1,
            "no second internal provider is registered once the first is applied");
        Ck2NetRuntime.EndMod();

        // Outside Configure nothing is declared.
        mark = Mark();
        int namesBefore = DeclaredNames.Count;
        Net.DynamicModifier("cf_dyn_outside", b => b.Martial = ch => 1f);
        Check(DeclaredNames.Count == namesBefore &&
              CountSince(mark, "declared outside a mod's Configure - refused") == 1,
            "a dynamic modifier declared outside Configure is refused with one line and declares nothing");

        // A rejected Configure discards the declarations of both surfaces.
        Ck2NetRuntime.BeginMod("dynbad");
        Net.DynamicModifier("cf_dyn_rejected", b => b.Martial = ch => 1f);
        Ck2NetRuntime.DiscardPending("dynbad");
        Ck2NetRuntime.EndMod();
        Ck2NetRuntime.BeginMod("dynmodc");
        mark = Mark();
        Net.DynamicModifier("cf_dyn_rejected", b => b.Martial = ch => 1f);
        Check(CountSince(mark, "already declared") == 0,
            "a rejected Configure's dynamic declaration is discarded: the key declares again");
        Ck2NetRuntime.EndMod();

        // Both CK2NET co-save sections are reserved: a mod id that claims either is refused.
        foreach (string section in new[] { "ck2net.dynamic_modifier", "ck2net.custom_modifier" })
        {
            Ck2NetRuntime.BeginMod(section);
            mark = Mark();
            Net.Set(section, 1);
            Check(CountSince(mark, "is reserved for CK2NET's own store") == 1 &&
                  FirstLineSince(mark, "is reserved").Contains("mod id '" + section + "'"),
                "a mod id naming CK2NET's own co-save section '" + section + "' is refused with one line");
            Ck2NetRuntime.EndMod();
        }
    }

    private static void CheckPresence()
    {
        Character c42 = CharacterAt(CharacterId42);
        Check(c42.IsValid && c42.Id == CharacterId42, "the character stand-in resolves id 42");

        Check(!c42.HasDynamicModifier(StatKey), "a character holds no dynamic presence before an Add");
        Check(Contribute(c42).Count == 0, "a character with no presence contributes nothing");

        int mark = Mark();
        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        bool added = c42.AddDynamicModifier(StatKey);
        Check(added && c42.HasDynamicModifier(StatKey), "AddDynamicModifier records presence and HasDynamicModifier sees it");
        Check(_invalidateCalls == 1 && _invalidateCharacter == CharacterPointers[0],
            "AddDynamicModifier requests the recalculation for this character in the same call");
        Check(CountSince(mark, "ck2net:") == 0, "an added dynamic presence logs nothing");

        // Add is presence-only: a second Add answers false with no request and no line.
        _invalidateCalls = 0;
        mark = Mark();
        Check(!c42.AddDynamicModifier(StatKey) && _invalidateCalls == 0 &&
              c42.HasDynamicModifier(StatKey) && CountSince(mark, "ck2net:") == 0,
            "AddDynamicModifier on a character that already holds the key is false, with no request and no line");

        // Remove drops presence and requests the recalculation; a second Remove answers false.
        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        mark = Mark();
        bool removed = c42.RemoveDynamicModifier(StatKey);
        Check(removed && !c42.HasDynamicModifier(StatKey) &&
              _invalidateCalls == 1 && _invalidateCharacter == CharacterPointers[0] &&
              CountSince(mark, "ck2net:") == 0,
            "RemoveDynamicModifier drops presence and requests the recalculation");
        Check(Contribute(c42).Count == 0, "a removed dynamic key contributes nothing");
        _invalidateCalls = 0;
        mark = Mark();
        Check(!c42.RemoveDynamicModifier(StatKey) && _invalidateCalls == 0 &&
              CountSince(mark, "ck2net:") == 0,
            "RemoveDynamicModifier with no presence is false with no request and no line");

        // Undeclared key: refused with one line per call, deduped.
        mark = Mark();
        _invalidateCalls = 0;
        Check(!c42.AddDynamicModifier(MissingKey) && !c42.RemoveDynamicModifier(MissingKey) &&
              !c42.HasDynamicModifier(MissingKey),
            "an undeclared key is refused by every dynamic surface member");
        Check(_invalidateCalls == 0 && !c42.HasDynamicModifier(MissingKey),
            "a refused undeclared-key call records nothing and requests nothing");
        Check(CountSince(mark, "is not declared") == 3 &&
              CountAtLevelSince(mark, "is not declared", Ck2NetRuntime.LogLevelWarning) == 3,
            "each refused call logs one warning line naming the undeclared key: " +
            FirstLineSince(mark, "is not declared"));
        mark = Mark();
        Check(!c42.AddDynamicModifier(MissingKey) && CountSince(mark, "is not declared") == 0,
            "the same undeclared-key refusal is deduped per call and key");
        mark = Mark();
        Check(!c42.AddDynamicModifier(CollisionCustomKey) &&
              CountSince(mark, "dynamic modifier '" + CollisionCustomKey + "' is not declared") == 1,
            "a key declared as a custom modifier is not a declared dynamic key: refused with one line");

        // An empty key is refused by every surface member.
        mark = Mark();
        Check(!c42.AddDynamicModifier("") && CountSince(mark, "the key is empty") == 1,
            "AddDynamicModifier refuses an empty key with one line");
        mark = Mark();
        Check(!c42.HasDynamicModifier("") && CountSince(mark, "the key is empty") == 1,
            "HasDynamicModifier refuses an empty key with one line");

        // An invalid handle is refused with one line per call.
        mark = Mark();
        Character empty = default;
        Check(!empty.AddDynamicModifier(StatKey) && !empty.RemoveDynamicModifier(StatKey) &&
              !empty.HasDynamicModifier(StatKey) &&
              CountSince(mark, "the character handle is empty or invalid") == 3,
            "an empty character handle is refused with one line per call");

        // A dynamic modifier is not an engine modifier.
        Check(_addModifierCalls == 0 && _hasModifierCalls == 0,
            "no dynamic-modifier call reached the engine's modifier list (no AddModifier, no HasModifier)");
    }

    private static void CheckEvaluation()
    {
        Character c42 = CharacterAt(CharacterId42);
        Character c43 = CharacterAt(CharacterId43);

        // Two characters, per-character lambda results from the character's own state (its Id).
        Check(c42.AddDynamicModifier(StatKey), "the first character holds the stat key");
        var first = Contribute(c42);
        Check(first.Count == 1 && first[0].Name == StatKey,
            "the provider delivers one contribution for the held key, named after the key");
        Check(SlotOf(first, StatKey, SlotMartial) == 2000,
            "character 42's martial slot is the lambda's result for it: 2 = 2000 milli (got " +
            SlotOf(first, StatKey, SlotMartial).ToString(CultureInfo.InvariantCulture) + ")");
        Check(SlotOf(first, StatKey, SlotPrestige) == 1500,
            "a constant lambda contributes its slot: prestige 1.5 = 1500 milli");
        Check(SlotOf(first, StatKey, SlotLearning) == 0,
            "a slot whose lambda is null contributes 0");

        Check(Contribute(c43).Count == 0, "another character with no presence gets no contribution");
        Check(c43.AddDynamicModifier(StatKey), "the second character holds the same key");
        var second = Contribute(c43);
        Check(second.Count == 1 && SlotOf(second, StatKey, SlotMartial) == 5000 &&
              SlotOf(second, StatKey, SlotPrestige) == 1500,
            "character 43 evaluates the same slot lambda to its own value: 5 = 5000 milli");

        // The value follows the character's state at each recalculation: nothing per character is
        // stored but presence, and the lambda re-reads the character every time.
        Check(c42.AddDynamicModifier(StateKey), "character 42 holds the state-reading key");
        var learningSix = Contribute(c42);
        Check(learningSix.Count == 2 &&
              learningSix.Any(entry => entry.Name == StateKey) &&
              SlotOf(learningSix, StateKey, SlotLearning) == 3000,
            "the state lambda reads the character: learning 6 * 0.5 = 3000 milli");
        Learning[CharacterPointers[0]] = 10;
        var learningTen = Contribute(c42);
        Check(SlotOf(learningTen, StateKey, SlotLearning) == 5000,
            "at the next recalculation the value follows the changed state: learning 10 * 0.5 = 5000 milli");
        Check(SlotOf(learningTen, StatKey, SlotMartial) == 2000,
            "the other held key keeps its own evaluation in the same recalculation");
        Learning[CharacterPointers[0]] = 6;

        // Two held dynamic keys contributing the same slot stay two source blocks; the engine's
        // own recalculation sums every source block, so overlapping slots add up.
        Check(c42.AddDynamicModifier(SecondKey), "character 42 also holds the second key");
        var both = Contribute(c42);
        Check(both.Count == 3 && HasName(both, StatKey) && HasName(both, StateKey) &&
              HasName(both, SecondKey) && SlotOf(both, SecondKey, SlotMartial) == 0 &&
              SlotOf(both, SecondKey, 86) == 3000,
            "three held keys contribute three separate blocks; the second key carries only its own slot");

        Check(c42.RemoveDynamicModifier(StateKey), "the state-reading key is removed");
        Check(c42.RemoveDynamicModifier(SecondKey), "the second key is removed");
        Check(c43.RemoveDynamicModifier(StatKey) && c42.RemoveDynamicModifier(StatKey),
            "both characters' presence is removed");
        Check(Contribute(c42).Count == 0 && Contribute(c43).Count == 0,
            "no presence means no contribution");
    }

    private static void CheckThrowingLambda()
    {
        Character c42 = CharacterAt(CharacterId42);
        Check(c42.AddDynamicModifier(ThrowKey), "character 42 holds the throwing key");
        int mark = Mark();
        var contributions = Contribute(c42);
        Check(contributions.Count == 1 && SlotOf(contributions, ThrowKey, SlotMartial) == 0 &&
              SlotOf(contributions, ThrowKey, SlotDiplomacy) == 1250,
            "a throwing slot contributes 0 while the block's other slots still evaluate (diplomacy 1.25 = 1250)");
        Check(CountSince(mark, "'" + ThrowKey + "' slot 'martial' threw") == 1 &&
              CountAtLevelSince(mark, "contributes 0", Ck2NetRuntime.LogLevelWarning) == 1,
            "the throwing slot logs one warning line naming the key and slot: " +
            FirstLineSince(mark, "threw"));
        mark = Mark();
        var again = Contribute(c42);
        Check(SlotOf(again, ThrowKey, SlotMartial) == 0 &&
              SlotOf(again, ThrowKey, SlotDiplomacy) == 1250 &&
              CountSince(mark, "threw") == 0,
            "a second recalculation treats the slot as 0 again and does not repeat the line");
        Check(c42.RemoveDynamicModifier(ThrowKey), "the throwing key is removed");
    }

    private static void CheckPersistence(string tempRoot)
    {
        Character c42 = CharacterAt(CharacterId42);
        Character c43 = CharacterAt(CharacterId43);
        Check(c42.AddDynamicModifier(StatKey) && c42.AddDynamicModifier(StateKey) &&
              c43.AddDynamicModifier(StatKey),
            "presence is staged for the persistence check");

        string folder = Path.Combine(tempRoot, "save");
        string savePath = WritePlainSave(Path.Combine(folder, "save games", "Probe.ck2"),
            "0123456789abcdef0123456789abcdef");
        string cosavePath = CoSave.CosavePath(savePath);

        int mark = Mark();
        CoSave.Save(savePath, 0, false, false);
        Check(File.Exists(cosavePath) && CountSince(mark, "co-save: wrote '") == 1,
            "a game save writes the co-save holding the dynamic presence");
        using (JsonDocument document = JsonDocument.Parse(File.ReadAllText(cosavePath)))
        {
            JsonElement section = document.RootElement.GetProperty("mods")
                .GetProperty("ck2net.dynamic_modifier");
            JsonElement entry = section.GetProperty("entities").GetProperty("character")
                .GetProperty("42").GetProperty(StateKey);
            Check(entry.GetProperty("type").GetString() == "System.Boolean" &&
                  entry.GetProperty("value").GetBoolean(),
                "the presence is stored as a character entity entry with a boolean true value");
            Check(section.GetProperty("entities").GetProperty("character").GetProperty("43")
                      .GetProperty(StatKey).GetProperty("value").GetBoolean(),
                "a second character's presence is stored under its own id");
        }

        // Clearing the store drops the mirror: nothing contributes before a load.
        CoSave.Clear();
        Check(!c42.HasDynamicModifier(StatKey) && Contribute(c42).Count == 0,
            "clearing the store drops the mirror");

        // Load: the seam warms the mirror, so the loaded characters contribute with no gap.
        CoSave.LoadBegin(savePath);
        mark = Mark();
        CoSave.LoadEnd(savePath, false);
        Check(CountSince(mark, "refused") == 0, "the load logs no refusal");
        var loaded = Contribute(c42);
        Check(loaded.Count == 2 && HasName(loaded, StatKey) && HasName(loaded, StateKey) &&
              SlotOf(loaded, StatKey, SlotMartial) == 2000 &&
              SlotOf(loaded, StateKey, SlotLearning) == 3000,
            "after LoadEnd the provider evaluates the loaded presence without any surface call (warm on the load seam)");
        Check(Contribute(c43).Count == 1 && SlotOf(Contribute(c43), StatKey, SlotMartial) == 5000,
            "every loaded character is warm");
        Check(c42.HasDynamicModifier(StatKey) && c42.HasDynamicModifier(StateKey) &&
              !c42.HasDynamicModifier(ThrowKey),
            "presence comes back from the loaded store");

        // Remove/Add work on a loaded character and persist again.
        bool removed = c42.RemoveDynamicModifier(StateKey);
        CoSave.Save(savePath, 0, false, false);
        using (JsonDocument document = JsonDocument.Parse(File.ReadAllText(cosavePath)))
        {
            JsonElement characters = document.RootElement.GetProperty("mods")
                .GetProperty("ck2net.dynamic_modifier").GetProperty("entities").GetProperty("character");
            Check(removed && !characters.GetProperty("42").TryGetProperty(StateKey, out _) &&
                  characters.GetProperty("42").TryGetProperty(StatKey, out _),
                "a removal on a loaded character is written back at the next save");
        }

        // An ironman load clears the store and the mirror.
        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(savePath, true);
        Check(Contribute(c42).Count == 0 && !c42.HasDynamicModifier(StatKey),
            "an ironman load clears the store and the mirror");

        // Back to a loaded state for the lazy-warm proof.
        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(savePath, false);
        Check(Contribute(c42).Count == 1 && Contribute(c43).Count == 1 &&
              c42.HasDynamicModifier(StatKey) && !c42.HasDynamicModifier(StateKey),
            "the store reloads for the next check");
    }

    private static void CheckLazyWarm()
    {
        Character c42 = CharacterAt(CharacterId42);
        string folder = Path.Combine(Path.GetTempPath(),
            "ck2net-dynamicmod-" + Environment.ProcessId.ToString(CultureInfo.InvariantCulture));
        string savePath = Path.Combine(folder, "save", "save games", "Probe.ck2");
        Check(File.Exists(CoSave.CosavePath(savePath)),
            "the persistence co-save is still on disk for the lazy warm");

        // A load seam off the game thread leaves the mirror cold; the next game-thread surface
        // call warms it.
        CoSave.LoadBegin(savePath);
        int mark = Mark();
        Task load = Task.Run(() => CoSave.LoadEnd(savePath, false));
        load.Wait();
        Check(CountSince(mark, "refused") == 0, "a load off the game thread logs no refusal");
        Check(Contribute(c42).Count == 0,
            "a load whose warm ran off the game thread leaves the mirror cold (the provider touches no co-save)");
        bool warmByCall = c42.HasDynamicModifier(StatKey);
        Check(warmByCall, "the first game-thread surface call warms the mirror lazily");
        var delivered = Contribute(c42);
        Check(delivered.Count == 1 && SlotOf(delivered, StatKey, SlotMartial) == 2000,
            "the lazily warmed mirror evaluates the same block");

        // The provider body itself runs off the game thread the same way.
        int threadCount = -1;
        int threadSlot = int.MinValue;
        mark = Mark();
        Task work = Task.Run(() =>
        {
            var off = ModifierSurface.Contribute(c42);
            threadCount = off.Count;
            threadSlot = SlotOf(off, StatKey, SlotMartial);
        });
        work.Wait();
        Check(threadCount == 1 && threadSlot == 2000 && CountSince(mark, "refused") == 0,
            "the provider body runs off the game thread on the mirror with no co-save call and no refusal line");
    }

    private static void CheckThreadRules()
    {
        Character c42 = CharacterAt(CharacterId42);
        bool offAdd = true;
        bool offRemove = true;
        bool offHas = true;
        int beforeInvalidate = _invalidateCalls;
        int mark = Mark();
        Task work = Task.Run(() =>
        {
            offAdd = c42.AddDynamicModifier(StatKey);
            offRemove = c42.RemoveDynamicModifier(StatKey);
            offHas = c42.HasDynamicModifier(StatKey);
        });
        work.Wait();
        Check(!offAdd && !offRemove && !offHas,
            "every dynamic-modifier surface call off the game thread answers false");
        Check(_invalidateCalls == beforeInvalidate,
            "a refused off-thread call requests no recalculation");
        Check(CountAtLevelSince(mark, "refused: not on the game thread",
                  Ck2NetRuntime.LogLevelWarning) == 3,
            "each off-thread refusal logs one warning line: " +
            FirstLineSince(mark, "not on the game thread"));
        Check(c42.HasDynamicModifier(StatKey), "the off-thread calls changed nothing");
        var delivered = Contribute(c42);
        Check(SlotOf(delivered, StatKey, SlotMartial) == 2000,
            "the presence stands after the refused off-thread calls");
        c42.RemoveDynamicModifier(StatKey);
    }
}
