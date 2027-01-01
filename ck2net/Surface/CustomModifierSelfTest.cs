using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The custom-modifier surface harness: the declaration, the per-character store with its additive merge and co-save persistence, the internal provider body and the invalidation call, over a stand-in host table and temp folders.</summary>
internal static unsafe class CustomModifierSelfTest
{
    private const int CharacterId42 = 42;
    private const int CharacterId43 = 43;
    private const string MasteryKey = "cf_arms_mastery";
    private const string SecondKey = "cf_second";
    private const string BareKey = "cf_bare";
    private const string MissingKey = "cf_never_declared";

    private const int SlotPrestige = 41;
    private const int SlotMartial = 85;
    private const int SlotIntrigue = 86;
    private const int SlotDiplomacy = 87;
    private const int SlotStewardship = 88;
    private const int SlotPiety = 42;

    private static readonly nint[] CharacterPointers = { 0x100, 0x108 };
    private static readonly int[] CharacterIds = { CharacterId42, CharacterId43 };

    private static readonly List<string> Lines = new();
    private static readonly List<int> Levels = new();
    private static readonly List<(string Name, int[] Milli)> Delivered = new();
    private static readonly List<string> DeclaredKinds = new();
    private static readonly List<string> DeclaredMods = new();
    private static readonly List<string> DeclaredNames = new();
    private static readonly Dictionary<string, long> LastDeclared = new(StringComparer.Ordinal);

    private static int _failures;
    private static int _characterByIdCalls;
    private static int _providerCalls;
    private static string _providerId = string.Empty;
    private static nint _providerBody;
    private static nint _providerState;
    private static byte _providerAccept = 1;
    private static int _invalidateCalls;
    private static nint _invalidateCharacter;
    private static byte _invalidateAnswer = 1;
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
        _characterByIdCalls += 1;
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
    private static int StandInDeclareContent(nint kind, nint modId, nint name, int order, int hasOrder,
        nint fields, int fieldCount)
    {
        DeclaredKinds.Add(Marshal.PtrToStringUTF8(kind) ?? string.Empty);
        DeclaredMods.Add(Marshal.PtrToStringUTF8(modId) ?? string.Empty);
        DeclaredNames.Add(Marshal.PtrToStringUTF8(name) ?? string.Empty);
        LastDeclared.Clear();
        for (int index = 0; index < fieldCount; ++index)
        {
            DeclaredFieldWire wire = ((DeclaredFieldWire*)fields)[index];
            LastDeclared[Marshal.PtrToStringUTF8(wire.Field) ?? string.Empty] = wire.Integer;
        }
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInRegisterModifierProvider(nint id, nint body, nint state)
    {
        _providerCalls += 1;
        _providerId = Marshal.PtrToStringUTF8(id) ?? string.Empty;
        _providerBody = body;
        _providerState = state;
        return _providerAccept;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInProviderSink(nint sinkState, nint name, nint milli)
    {
        var slots = new int[ModifierBlock.SlotCount];
        Marshal.Copy(milli, slots, 0, ModifierBlock.SlotCount);
        Delivered.Add((Marshal.PtrToStringUTF8(name) ?? string.Empty, slots));
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static byte StandInInvalidateModifiers(nint character)
    {
        _invalidateCalls += 1;
        _invalidateCharacter = character;
        return _invalidateAnswer;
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

    /// <summary>Calls the provider body the stand-in was handed, the way the character recalculation does, and answers the delivered count; the sink copies each contribution.</summary>
    private static int CallProvider(nint character)
    {
        Delivered.Clear();
        if (_providerBody == 0)
            return 0;
        var body = (delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int>)_providerBody;
        return body(character, _providerState,
            (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&StandInProviderSink, 0);
    }

    private static int DeliveredSlot(int index, int slot) =>
        index < Delivered.Count && Delivered[index].Milli.Length > slot ? Delivered[index].Milli[slot] : int.MinValue;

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
        Console.WriteLine("\n[custom modifiers: declaration, store, merge, persistence and provider]");
        _failures = 0;
        lock (Lines)
        {
            Lines.Clear();
            Levels.Clear();
        }
        _characterByIdCalls = 0;
        _providerCalls = 0;
        _providerId = string.Empty;
        _providerBody = 0;
        _providerState = 0;
        _providerAccept = 1;
        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        _invalidateAnswer = 1;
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
            "ck2net-custommod-" + Environment.ProcessId.ToString(CultureInfo.InvariantCulture));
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
            Check(bound == Ck2NetRuntime.BindOk, $"the custom-modifier stand-in table binds (result {bound})");
            if (bound != Ck2NetRuntime.BindOk)
                return _failures;

            GameThreadDispatcher.Attach();
            Check(GameThreadDispatcher.IsGameThread, "the test thread is the attached game thread");

            CoSave.Clear();
            Ck2NetRuntime.EndMod();
            Ck2NetRuntime.ExitCallerMod(null);
            CheckDeclaration();
            CheckSurface();
            CheckProvider();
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
            ? "custom-modifier self-test: ok"
            : "custom-modifier self-test: " + _failures + " failure(s)");
        return _failures;
    }

    private static void CheckDeclaration()
    {
        CoSave.Clear();

        bool nullThrew = false;
        try
        {
            Net.CustomModifier(null!);
        }
        catch (ArgumentNullException)
        {
            nullThrew = true;
        }
        Check(nullThrew, "a null custom modifier key throws ArgumentNullException");

        bool blankThrew = false;
        try
        {
            Net.CustomModifier("   ");
        }
        catch (ArgumentException)
        {
            blankThrew = true;
        }
        Check(blankThrew, "a blank custom modifier key throws ArgumentException");

        int mark = Mark();
        Ck2NetRuntime.BeginMod("moda");
        Net.CustomModifier(MasteryKey, b =>
        {
            b.Martial = 2;
            b.MonthlyCharacterPrestige = 0.5f;
            b.Stewardship = 3;
        }, 3);
        Check(DeclaredKinds.Count == 1 && DeclaredKinds[0] == "event_modifier" &&
              DeclaredMods[0] == "moda" && DeclaredNames[0] == MasteryKey,
            "net.CustomModifier declares one event_modifier definition named after the key: " +
            string.Join(",", DeclaredNames));
        Check(LastDeclared.TryGetValue("icon", out long icon) && icon == 3,
            "the icon is written onto the declared definition");
        Check(LastDeclared.TryGetValue("martial", out long _) &&
              LastDeclared.TryGetValue("monthly_character_prestige", out long _) &&
              LastDeclared.TryGetValue("stewardship", out long _),
            "the base block writer's slots are written onto the declared definition");
        Check(_providerCalls == 0 && _providerId.Length == 0,
            "the internal provider makes no host call during Configure");

        // A second key in the same Configure declares its definition and queues no second provider.
        Net.CustomModifier(SecondKey, b => b.Martial = 1);
        Check(DeclaredNames.Count == 2 && DeclaredNames[1] == SecondKey,
            "a second key in the same Configure declares its own definition");
        Check(!LastDeclared.ContainsKey("icon"),
            "a declaration with no icon writes no icon field onto the definition");

        // A duplicate of a key already declared by this mod is refused with one line and declares nothing.
        mark = Mark();
        int declaredBefore = DeclaredNames.Count;
        Net.CustomModifier(MasteryKey, b => b.Martial = 99);
        Check(DeclaredNames.Count == declaredBefore &&
              CountSince(mark, "already declared") == 1 &&
              CountAtLevelSince(mark, "already declared", Ck2NetRuntime.LogLevelWarning) == 1 &&
              CountSince(mark, MasteryKey) == 1,
            "a duplicate declaration of this mod's key is refused with one warning line and declares nothing: " +
            FirstLineSince(mark, "already declared"));
        Check(FirstLineSince(mark, "already declared").Contains("mod 'moda'"),
            "the duplicate refusal names the mod that declared the key");

        Ck2NetRuntime.ApplyPending();
        Check(_providerCalls == 1 && _providerId == CustomModifierProviderId && _providerBody != 0 &&
              _providerState != 0,
            "after Configure one internal modifier provider is registered under its id (" + CustomModifierProviderId + ")");

        Ck2NetRuntime.EndMod();

        // Another mod: a key of its own declares and queues no second provider; a key moda declared is refused.
        Ck2NetRuntime.BeginMod("modb");
        Net.CustomModifier(BareKey);
        Check(DeclaredNames.Count == declaredBefore + 1 && DeclaredNames[^1] == BareKey &&
              DeclaredMods[^1] == "modb",
            "another mod declares a key with no base body");
        mark = Mark();
        Net.CustomModifier(MasteryKey, b => b.Martial = 5);
        Check(CountSince(mark, "already declared") == 1 &&
              CountSince(mark, "mod 'moda'") == 1 &&
              DeclaredNames.Count == declaredBefore + 1,
            "a key another mod declared is refused with one line naming its declaring mod");
        Ck2NetRuntime.ApplyPending();
        Check(_providerCalls == 1,
            "no second internal provider is registered once the first is applied (one provider for the process)");
        Ck2NetRuntime.EndMod();

        // Outside Configure nothing is declared.
        mark = Mark();
        declaredBefore = DeclaredNames.Count;
        Net.CustomModifier("cf_outside", b => b.Martial = 1);
        Check(DeclaredNames.Count == declaredBefore &&
              CountSince(mark, "declared outside a mod's Configure - refused") == 1,
            "a custom modifier declared outside Configure is refused with one line and declares nothing");

        // CK2NET's own co-save section is reserved: a mod id that claims it is refused.
        Ck2NetRuntime.BeginMod("ck2net.custom_modifier");
        mark = Mark();
        Net.Set("k", 1);
        Check(CountSince(mark, "is reserved for CK2NET's own store") == 1 &&
              FirstLineSince(mark, "is reserved").Contains("mod id 'ck2net.custom_modifier'"),
            "a mod id naming CK2NET's own co-save section is refused with one line: " +
            FirstLineSince(mark, "is reserved"));
        Check(!Net.Has("k") && CountSince(mark, "is reserved for CK2NET's own store") == 2,
            "the reserved section holds nothing for that mod: Has is refused too");
        Ck2NetRuntime.EndMod();
    }

    private const string CustomModifierProviderId = "ck2net_custom_modifier";

    private static void CheckSurface()
    {
        Character c42 = Characters.ById(CharacterId42);
        Check(c42.IsValid && c42.Id == CharacterId42, "the character stand-in resolves id 42");

        // No custom block yet: no presence and no contribution.
        Check(!c42.HasCustomModifier(MasteryKey), "a character holds no custom block before a Set");
        Check(CallProvider(CharacterPointers[0]) == 0,
            "a character with no custom block contributes nothing");

        int mark = Mark();
        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        bool set = c42.SetCustomModifier(MasteryKey, b =>
        {
            b.Martial = 10;
            b.Diplomacy = 1;
        });
        Check(set && c42.HasCustomModifier(MasteryKey), "SetCustomModifier stores a block and HasCustomModifier sees it");
        Check(_invalidateCalls == 1 && _invalidateCharacter == CharacterPointers[0],
            "SetCustomModifier requests the recalculation for this character in the same call");
        Check(CountSince(mark, "ck2net:") == 0, "a stored custom block logs nothing");

        // Additive merge: final = declared base + custom per slot, in the engine's x1000 ints.
        Check(CallProvider(CharacterPointers[0]) == 1, "the provider delivers one contribution for the held key");
        Check(Delivered.Count == 1 && Delivered[0].Name == MasteryKey,
            "the contribution is named after the declared key");
        Check(DeliveredSlot(0, SlotMartial) == 12000,
            "martial merges additively: base 2 + custom 10 = 12000 milli (got " +
            DeliveredSlot(0, SlotMartial).ToString(CultureInfo.InvariantCulture) + ")");
        Check(DeliveredSlot(0, SlotPrestige) == 500,
            "a base-only slot stands on its own: monthly_character_prestige base 0.5 = 500 milli (got " +
            DeliveredSlot(0, SlotPrestige).ToString(CultureInfo.InvariantCulture) + ")");
        Check(DeliveredSlot(0, SlotStewardship) == 3000,
            "a base slot the custom block leaves unset contributes 0 and the base stands: stewardship 3000 milli");
        Check(DeliveredSlot(0, SlotDiplomacy) == 1000,
            "a custom-only slot contributes its custom value: diplomacy 1000 milli");
        Check(DeliveredSlot(0, SlotPiety) == 0,
            "a slot neither the base nor the custom block sets is 0");
        Check(CallProvider(CharacterPointers[1]) == 0,
            "another character holding no block gets no contribution");

        // A custom 0 cannot cancel a base value.
        Check(c42.SetCustomModifier(MasteryKey, b => b.Stewardship = 0),
            "SetCustomModifier replaces the whole custom block");
        CallProvider(CharacterPointers[0]);
        Check(DeliveredSlot(0, SlotStewardship) == 3000 && DeliveredSlot(0, SlotMartial) == 2000 &&
              DeliveredSlot(0, SlotDiplomacy) == 0,
            "Set replaces the custom block (martial 2, diplomacy gone) and a custom 0 leaves the base standing (stewardship 3)");

        // A negative custom value lowers a base.
        c42.ChangeCustomModifier(MasteryKey, b => b.Martial = -5);
        CallProvider(CharacterPointers[0]);
        Check(DeliveredSlot(0, SlotMartial) == -3000,
            "a negative custom value lowers the base: 2 + (-5) = -3000 milli");

        // Change hands the current custom block: readable, and untouched slots keep their value.
        SetBack(c42);
        mark = Mark();
        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        int readMartial = -1;
        bool changed = c42.ChangeCustomModifier(MasteryKey, b =>
        {
            readMartial = (int)b.Martial;
            b.Martial = b.Martial - 3;
        });
        Check(changed && readMartial == 10,
            "ChangeCustomModifier hands the current custom block to the body (martial read back as 10, got " +
            readMartial.ToString(CultureInfo.InvariantCulture) + ")");
        Check(_invalidateCalls == 1 && _invalidateCharacter == CharacterPointers[0],
            "ChangeCustomModifier requests the recalculation in the same call");
        CallProvider(CharacterPointers[0]);
        Check(DeliveredSlot(0, SlotMartial) == 9000 && DeliveredSlot(0, SlotDiplomacy) == 1000,
            "ChangeCustomModifier stores the mutated block: martial 2 + 7 = 9000 milli and diplomacy keeps its 1000");
        Check(CountSince(mark, "ck2net:") == 0, "a stored change logs nothing");

        // Change on a character with no block for the key is a no-op answering false.
        _invalidateCalls = 0;
        mark = Mark();
        bool noBlock = c42.ChangeCustomModifier(SecondKey, b => b.Martial = 1);
        Check(!noBlock && _invalidateCalls == 0 && !c42.HasCustomModifier(SecondKey) &&
              CountSince(mark, "ck2net:") == 0,
            "ChangeCustomModifier with no stored block is a no-op: false, no request, no line");

        // Remove drops the block; a second Remove answers false.
        _invalidateCalls = 0;
        _invalidateCharacter = 0;
        bool removed = c42.RemoveCustomModifier(MasteryKey);
        Check(removed && !c42.HasCustomModifier(MasteryKey) &&
              _invalidateCalls == 1 && _invalidateCharacter == CharacterPointers[0],
            "RemoveCustomModifier drops the block and requests the recalculation");
        Check(CallProvider(CharacterPointers[0]) == 0, "a removed custom block contributes nothing");
        _invalidateCalls = 0;
        mark = Mark();
        Check(!c42.RemoveCustomModifier(MasteryKey) && _invalidateCalls == 0 &&
              CountSince(mark, "ck2net:") == 0,
            "RemoveCustomModifier with no stored block is false with no request and no line");

        // Undeclared key: refused with one line, deduped.
        mark = Mark();
        _invalidateCalls = 0;
        Check(!c42.SetCustomModifier(MissingKey, b => b.Martial = 1) &&
              !c42.ChangeCustomModifier(MissingKey, b => b.Martial = 1) &&
              !c42.RemoveCustomModifier(MissingKey) && !c42.HasCustomModifier(MissingKey),
            "an undeclared key is refused by every surface member");
        Check(_invalidateCalls == 0 && !c42.HasCustomModifier(MissingKey),
            "a refused undeclared-key call stores nothing and requests nothing");
        Check(CountSince(mark, "is not declared") == 4 &&
              CountAtLevelSince(mark, "is not declared", Ck2NetRuntime.LogLevelWarning) == 4,
            "each refused call logs one warning line naming the undeclared key: " +
            FirstLineSince(mark, "is not declared"));
        mark = Mark();
        Check(!c42.SetCustomModifier(MissingKey, b => b.Martial = 1) && CountSince(mark, "is not declared") == 0,
            "the same undeclared-key refusal is deduped per call and key");

        // An empty key is refused by every surface member.
        mark = Mark();
        Check(!c42.SetCustomModifier("", b => b.Martial = 1) && CountSince(mark, "the key is empty") == 1,
            "an empty key is refused with one line");
        mark = Mark();
        Check(!c42.HasCustomModifier("") && CountSince(mark, "the key is empty") == 1,
            "HasCustomModifier refuses an empty key with one line");

        // An invalid handle is refused with one line.
        mark = Mark();
        Character empty = default;
        Check(!empty.SetCustomModifier(MasteryKey, b => b.Martial = 1) &&
              !empty.HasCustomModifier(MasteryKey) &&
              CountSince(mark, "the character handle is empty or invalid") == 2,
            "an empty character handle is refused with one line per call:" +
            " " + FirstLineSince(mark, "character handle"));

        // A body that throws leaves the stored block unchanged.
        c42.SetCustomModifier(MasteryKey, b => b.Martial = 10);
        bool threw = false;
        try
        {
            c42.SetCustomModifier(MasteryKey, b =>
            {
                b.Martial = 99;
                throw new InvalidOperationException("body");
            });
        }
        catch (InvalidOperationException)
        {
            threw = true;
        }
        CallProvider(CharacterPointers[0]);
        Check(threw && DeliveredSlot(0, SlotMartial) == 12000,
            "a body that throws stores nothing and leaves the previous block standing");
        c42.RemoveCustomModifier(MasteryKey);
    }

    private static void SetBack(Character character)
    {
        character.SetCustomModifier(MasteryKey, b =>
        {
            b.Martial = 10;
            b.Diplomacy = 1;
        });
    }

    private static void CheckProvider()
    {
        Character c42 = Characters.ById(CharacterId42);
        Character c43 = Characters.ById(CharacterId43);

        // Two characters, two keys: each contributes its own merged block, in declaration order.
        c42.SetCustomModifier(MasteryKey, b =>
        {
            b.Martial = 10;
            b.Diplomacy = 1;
        });
        c42.SetCustomModifier(SecondKey, b => b.Intrigue = 4);
        c43.SetCustomModifier(MasteryKey, b => b.Martial = 4);
        int delivered42 = CallProvider(CharacterPointers[0]);
        Check(delivered42 == 2 && Delivered[0].Name == MasteryKey && Delivered[1].Name == SecondKey,
            "one contribution per held key, in declaration order: " +
            (Delivered.Count > 0 ? string.Join(",", Delivered.ConvertAll(entry => entry.Name)) : "none"));
        Check(DeliveredSlot(0, SlotMartial) == 12000 && DeliveredSlot(0, SlotDiplomacy) == 1000 &&
              DeliveredSlot(0, SlotStewardship) == 3000 && Delivered[0].Milli.Length == ModifierBlock.SlotCount,
            "the first contribution carries the whole merged block in slot order");
        Check(DeliveredSlot(1, SlotMartial) == 1000 && DeliveredSlot(1, SlotIntrigue) == 4000 &&
              DeliveredSlot(1, SlotDiplomacy) == 0,
            "the second key merges its own base (martial 1) with its own custom block (intrigue 4)");
        int delivered43 = CallProvider(CharacterPointers[1]);
        Check(delivered43 == 1 && Delivered[0].Name == MasteryKey && DeliveredSlot(0, SlotMartial) == 6000 &&
              DeliveredSlot(0, SlotDiplomacy) == 0,
            "the other character gets only its own block: base 2 + custom 4 = 6000 milli");
        Check(CallProvider(0) == 0 && CallProvider(0x999) == 0,
            "an empty handle or an unknown character contributes nothing");

        // A key present on the character with no declaration contribution keeps the declared order:
        // the character holds the key, so it contributes even when every custom slot is 0.
        c42.SetCustomModifier(MasteryKey, b => { });
        CallProvider(CharacterPointers[0]);
        Check(Delivered.Count == 2 && DeliveredSlot(0, SlotMartial) == 2000 &&
              DeliveredSlot(0, SlotStewardship) == 3000 && DeliveredSlot(0, SlotPrestige) == 500,
            "an all-zero custom block leaves the declared base standing exactly");

        // A custom modifier is not an engine modifier: the surface and the provider never add or
        // ask the engine's modifier list.
        Check(_addModifierCalls == 0 && _hasModifierCalls == 0,
            "no custom-modifier call reached the engine's modifier list (no AddModifier, no HasModifier)");
    }

    private static void CheckPersistence(string tempRoot)
    {
        Character c42 = Characters.ById(CharacterId42);
        Character c43 = Characters.ById(CharacterId43);
        c42.SetCustomModifier(MasteryKey, b =>
        {
            b.Martial = 10;
            b.Diplomacy = 1;
        });
        c42.SetCustomModifier(SecondKey, b => b.Intrigue = 4);
        c43.SetCustomModifier(MasteryKey, b => b.Martial = 4);

        string folder = Path.Combine(tempRoot, "save");
        string savePath = WritePlainSave(Path.Combine(folder, "save games", "Probe.ck2"),
            "0123456789abcdef0123456789abcdef");
        string cosavePath = CoSave.CosavePath(savePath);

        int mark = Mark();
        CoSave.Save(savePath, 0, false, false);
        Check(File.Exists(cosavePath) && CountSince(mark, "co-save: wrote '") == 1,
            "a game save writes the co-save holding the custom blocks");
        using (JsonDocument document = JsonDocument.Parse(File.ReadAllText(cosavePath)))
        {
            JsonElement section = document.RootElement.GetProperty("mods")
                .GetProperty("ck2net.custom_modifier");
            JsonElement block = section.GetProperty("entities").GetProperty("character")
                .GetProperty("42").GetProperty(MasteryKey);
            JsonElement value = block.GetProperty("value");
            Check(block.GetProperty("type").GetString() == "System.Int32[]" &&
                  value.GetArrayLength() == ModifierBlock.SlotCount,
                "the custom block is stored as a character entity entry of 191 stored ints");
            Check(value[SlotMartial].GetInt32() == 10000 && value[SlotDiplomacy].GetInt32() == 1000 &&
                  value[SlotStewardship].GetInt32() == 0,
                "the stored ints are the custom block's own values (martial 10000, diplomacy 1000, stewardship 0)");
            Check(section.GetProperty("entities").GetProperty("character").GetProperty("43")
                      .GetProperty(MasteryKey).GetProperty("value")[SlotMartial].GetInt32() == 4000,
                "a second character's block is stored under its own id");
        }

        // Clearing the store drops the mirror: nothing contributes before a load.
        CoSave.Clear();
        Check(!c42.HasCustomModifier(MasteryKey) && CallProvider(CharacterPointers[0]) == 0,
            "clearing the store drops the mirror");

        // Load: the seam warms the mirror, so the loaded characters contribute with no gap.
        CoSave.LoadBegin(savePath);
        mark = Mark();
        CoSave.LoadEnd(savePath, false);
        Check(CountSince(mark, "refused") == 0, "the load logs no refusal");
        int delivered = CallProvider(CharacterPointers[0]);
        Check(delivered == 2 && Delivered[0].Name == MasteryKey && DeliveredSlot(0, SlotMartial) == 12000 &&
              DeliveredSlot(0, SlotStewardship) == 3000 && DeliveredSlot(0, SlotDiplomacy) == 1000,
            "after LoadEnd the provider contributes the loaded merged block without any surface call (warm on the load seam)");
        Check(CallProvider(CharacterPointers[1]) == 1 && DeliveredSlot(0, SlotMartial) == 6000,
            "every loaded character is warm");
        Check(c42.HasCustomModifier(MasteryKey) && c42.HasCustomModifier(SecondKey) &&
              !c42.HasCustomModifier(BareKey),
            "presence comes back from the loaded store");

        // Change/Remove work on a loaded block and persist again.
        bool changed = c42.ChangeCustomModifier(MasteryKey, b => b.Martial -= 5);
        CallProvider(CharacterPointers[0]);
        Check(changed && DeliveredSlot(0, SlotMartial) == 7000,
            "a loaded block is changeable: 2 + (10 - 5) = 7000 milli");
        CoSave.Save(savePath, 0, false, false);
        using (JsonDocument document = JsonDocument.Parse(File.ReadAllText(cosavePath)))
        {
            Check(document.RootElement.GetProperty("mods").GetProperty("ck2net.custom_modifier")
                      .GetProperty("entities").GetProperty("character").GetProperty("42")
                      .GetProperty(MasteryKey).GetProperty("value")[SlotMartial].GetInt32() == 5000,
                "a change to a loaded block is written back at the next save");
        }

        // An ironman load clears the store and the mirror.
        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(savePath, true);
        Check(CallProvider(CharacterPointers[0]) == 0 && !c42.HasCustomModifier(MasteryKey),
            "an ironman load clears the store and the mirror");

        // Back to a loaded state for the lazy-warm proof.
        CoSave.LoadBegin(savePath);
        CoSave.LoadEnd(savePath, false);
        Check(CallProvider(CharacterPointers[0]) == 2, "the store reloads for the next check");
    }

    private static void CheckLazyWarm()
    {
        Character c42 = Characters.ById(CharacterId42);
        string folder = Path.Combine(Path.GetTempPath(),
            "ck2net-custommod-" + Environment.ProcessId.ToString(CultureInfo.InvariantCulture));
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
        Check(CallProvider(CharacterPointers[0]) == 0,
            "a load whose warm ran off the game thread leaves the mirror cold (the provider touches no co-save)");
        bool warmByCall = c42.HasCustomModifier(MasteryKey);
        Check(warmByCall, "the first game-thread surface call warms the mirror lazily");
        int delivered = CallProvider(CharacterPointers[0]);
        Check(delivered == 2 && DeliveredSlot(0, SlotMartial) == 7000,
            "the lazily warmed mirror contributes the same merged block");

        // The provider body itself runs off the game thread the same way.
        int threadDelivered = -1;
        int threadSlot = int.MinValue;
        mark = Mark();
        Task work = Task.Run(() =>
        {
            threadDelivered = CallProvider(CharacterPointers[0]);
            threadSlot = DeliveredSlot(0, SlotMartial);
        });
        work.Wait();
        Check(threadDelivered == 2 && threadSlot == 7000 && CountSince(mark, "refused") == 0,
            "the provider body runs off the game thread on the mirror with no co-save call and no refusal line");
    }

    private static void CheckThreadRules()
    {
        Character c42 = Characters.ById(CharacterId42);
        c42.SetCustomModifier(MasteryKey, b => b.Martial = 10);
        CoSave.Save(Path.Combine(Path.GetTempPath(),
                "ck2net-custommod-" + Environment.ProcessId.ToString(CultureInfo.InvariantCulture),
                "save", "save games", "Probe.ck2"), 0, false, false);

        bool offSet = true;
        bool offChange = true;
        bool offRemove = true;
        bool offHas = true;
        int beforeInvalidate = _invalidateCalls;
        int mark = Mark();
        Task work = Task.Run(() =>
        {
            offSet = c42.SetCustomModifier(MasteryKey, b => b.Martial = 1);
            offChange = c42.ChangeCustomModifier(MasteryKey, b => b.Martial = 2);
            offRemove = c42.RemoveCustomModifier(MasteryKey);
            offHas = c42.HasCustomModifier(MasteryKey);
        });
        work.Wait();
        Check(!offSet && !offChange && !offRemove && !offHas,
            "every custom-modifier surface call off the game thread answers false");
        Check(_invalidateCalls == beforeInvalidate,
            "a refused off-thread call requests no recalculation");
        Check(CountAtLevelSince(mark, "refused: not on the game thread",
                  Ck2NetRuntime.LogLevelWarning) == 4,
            "each off-thread refusal logs one warning line: " +
            FirstLineSince(mark, "not on the game thread"));
        Check(c42.HasCustomModifier(MasteryKey), "the off-thread calls changed nothing");
        CallProvider(CharacterPointers[0]);
        Check(DeliveredSlot(0, SlotMartial) == 12000,
            "the block stands after the refused off-thread calls");
        c42.RemoveCustomModifier(MasteryKey);
    }
}
