using System;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;
using Ck2Net.Api.Content;

namespace Ck2Net.Surface;

/// <summary>The generated-type harness: every entity type the manifest produced has the hand-count pair the generator promises, the worked-example members exist with both accessors.</summary>
internal static unsafe partial class BaseSelfTest
{
    private const BindingFlags Declared =
        BindingFlags.Public | BindingFlags.NonPublic | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;

    private static string? GameDir =>
        Environment.GetEnvironmentVariable("CK2_GAME_EXE") is { Length: > 0 } exe ? Path.GetDirectoryName(exe) : null;

    private static int _failures;

    internal static int Run()
    {
        CheckMember(typeof(Character), "Age");
        CheckMember(typeof(Character), "Id");
        CheckMember(typeof(Character), "IsValid");
        CheckGeneratedPath();
        CheckYearOfBirthPath();
        CheckCharacterBatch();
        CheckFertilityPair();
        CheckScorePair();
        CheckVariableMembers();
        CheckAttributePairs();
        CheckTraitSurface();
        CheckReligionSurface();
        CheckCultureSurface();
        CheckMember(typeof(Building), "Holding");
        CheckContentBag();
        CheckModifierBlock();
        CheckHandCounts();
        CheckIdentitySurface();
        CheckEventFamily();
        CheckDecisionFamily();
        CheckLocalisationKeys();
        CheckDerivedKeysAgainstShipment();

        RestoreHost();
        Console.WriteLine(_failures == 0
            ? "base self-test: ok"
            : "base self-test: " + _failures + " failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    private static void CheckMember(Type type, string name)
    {
        PropertyInfo? property = type.GetProperty(name, Declared);
        bool exists = property is not null;
        bool get = property?.GetMethod is { IsPublic: true };
        bool set = property?.SetMethod is { IsPublic: true };
        Console.WriteLine("  " + (exists && get && set ? "ok   " : "FAIL ") + " " + type.Name + "." + name + " : " +
            (property is null ? "missing" : property.PropertyType.Name + " [" + (get ? "get" : "-") + "; " + (set ? "set" : "-") + "]"));
        if (!exists || !get || !set)
            _failures++;
    }

    /// <summary>The first 20 members of the Character surface, by shipped usage.</summary>
    private static void CheckCharacterBatch()
    {
        // key, member, shape, method parameters (empty for a property)
        (string Key, string Member, Type Shape, Type[] Parameters)[] rows =
        {
            ("trait", "HasTrait", typeof(bool), new[] { typeof(string) }),
            ("has_character_flag", "HasFlag", typeof(bool), new[] { typeof(string) }),
            ("from", "From", typeof(Character), Array.Empty<Type>()),
            ("culture", "SameCultureAs", typeof(bool), new[] { typeof(Character) }),
            ("clr_character_flag", "ClearFlag", typeof(void), new[] { typeof(string) }),
            ("set_character_flag", "SetFlag", typeof(void), new[] { typeof(string) }),
            ("opinion", "OpinionOf", typeof(int), new[] { typeof(Character) }),
            ("root", "Root", typeof(Character), Array.Empty<Type>()),
            ("age", "Age", typeof(int), Array.Empty<Type>()),
            ("prestige", "Prestige", typeof(double), Array.Empty<Type>()),
            ("liege", "Liege", typeof(Character), Array.Empty<Type>()),
            ("holder_scope", "HolderScope", typeof(Character), Array.Empty<Type>()),
            ("has_law", "HasLaw", typeof(bool), new[] { typeof(string) }),
            ("piety", "Piety", typeof(double), Array.Empty<Type>()),
            ("fromfrom", "Fromfrom", typeof(Character), Array.Empty<Type>()),
            ("learning", "Learning", typeof(int), Array.Empty<Type>()),
            ("owner", "Owner", typeof(Character), Array.Empty<Type>()),
            ("tier", "HasTier", typeof(bool), new[] { typeof(TitleRank) }),
            ("dynasty", "SameDynastyAs", typeof(bool), new[] { typeof(Character) }),
            ("martial", "Martial", typeof(int), Array.Empty<Type>()),
        };
        foreach ((string key, string member, Type shape, Type[] parameters) in rows)
            CheckShape(typeof(Character), member, shape, key, parameters);

        CheckShape(typeof(Character), "Dynasty", typeof(long), "dynasty (raw @0xc0)");
    }

    /// <summary>The fertility and health pairs: the base slot is engine-internal, the effective slot is recomputed by the engine, and the hand member converts the stored thousandths. 0x140B0F670#L21, 0x140B0EC30#L21</summary>
    private static void CheckFertilityPair()
    {
        CheckGetterAndRefusingSetter(typeof(Character), "BaseFertility", typeof(int));
        CheckGetterAndRefusingSetter(typeof(Character), "FertilityMilli", typeof(int));
        CheckGetterAndRefusingSetter(typeof(Character), "HealthMilli", typeof(int));
        CheckReadOnly(typeof(Character), "Fertility", typeof(double));
        CheckReadOnly(typeof(Character), "Health", typeof(double));
    }

    /// <summary>The score pair: ScoreMilli is the seeded raw int at record+0xb0 -> +0x40, and Score converts it from thousandths. 0x1407FF400#L123-L131, 0x14022CC40#L774-L777</summary>
    private static void CheckScorePair()
    {
        CheckGetterAndRefusingSetter(typeof(Character), "ScoreMilli", typeof(int));
        CheckReadOnly(typeof(Character), "Score", typeof(double));
        string path = ManifestPath("Character", "ScoreMilli");
        Check(path == "@0x28*@0xb0*@0x40:i32", "Character.ScoreMilli path : " + (path == "" ? "missing" : path));
    }

    /// <summary>The five attribute pairs: the computed member is GET ONLY, and that has no setter.</summary>
    private static void CheckAttributePairs()
    {
        (string Total, string Base)[] rows =
        {
            ("Diplomacy", "BaseDiplomacy"),
            ("Martial", "BaseMartial"),
            ("Stewardship", "BaseStewardship"),
            ("Intrigue", "BaseIntrigue"),
            ("Learning", "BaseLearning"),
        };
        foreach ((string total, string baseName) in rows)
        {
            PropertyInfo? computed = typeof(Character).GetProperty(total, Declared);
            MethodInfo? computedTry = typeof(Character).GetMethod("TrySet" + total, Declared);
            bool computedGet = computed?.GetMethod is { IsPublic: true };
            bool computedSet = computed?.SetMethod is not null;
            bool computedOk = computed is not null && computedGet && !computedSet &&
                              computed.PropertyType == typeof(int) && computedTry is null;
            Console.WriteLine("  " + (computedOk ? "ok   " : "FAIL ") + " Character." + total + " : " +
                (computed is null ? "missing" : computed.PropertyType.Name + " [" +
                 (computedGet ? "get" : "-") + "; " + (computedSet ? "set" : "-") + "]") +
                (computedTry is null ? string.Empty : " plus a TrySet" + total) +
                " - get only, Base" + total + " is the write");
            if (!computedOk) _failures++;

            PropertyInfo? stored = typeof(Character).GetProperty(baseName, Declared);
            bool storedGet = stored?.GetMethod is { IsPublic: true };
            bool storedSet = stored?.SetMethod is { IsPublic: true };
            bool storedOk = stored is not null && storedGet && storedSet &&
                            stored.PropertyType == typeof(sbyte);
            Console.WriteLine("  " + (storedOk ? "ok   " : "FAIL ") + " Character." + baseName + " : " +
                (stored is null ? "missing" : stored.PropertyType.Name + " [" +
                 (storedGet ? "get" : "-") + "; " + (storedSet ? "set" : "-") + "]") +
                " - the stored base, assignable");
            if (!storedOk) _failures++;
        }
    }

    private static int _readMember = -1;
    private static int _readWitness = -1;
    private static long _readValue;
    private static int _readCalls;
    private static int _readLastMember = -1;
    private static int _readLastWitness = -1;
    private static int _wealthCalls;
    private static long _wealthRaw;
    private static int _setWealthCalls;
    private static double _setWealthValue;
    private static long _prestigeField;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInBaseRead(nint pointer, int entity, int member, int witness, long* outValue)
    {
        _readCalls += 1;
        _readLastMember = member;
        _readLastWitness = witness;
        if (pointer == 0)
            return 0; // an empty handle: nothing read
        if (_setterMode && entity == Character.kEntityCharacter)
        {
            if (member == Character.kPietyMilli)
            {
                *outValue = _pietyField;
                return 1;
            }
            if (member == Character.kPrestigeMilli)
            {
                *outValue = _prestigeField;
                return 1;
            }
            if (member == Character.kBaseMartial)
            {
                if (_refuseMartialRead)
                    return -1;
                *outValue = _martialField;
                return 1;
            }
            if (member == Character.kFertilityMilli)
            {
                *outValue = _fertilityField;
                return 1;
            }
            if (member == Character.kHealthMilli)
            {
                *outValue = _healthField;
                return 1;
            }
            if (member == Character.kScoreMilli)
            {
                *outValue = _scoreField;
                return 1;
            }
        }
        if (entity != Character.kEntityCharacter || member != _readMember || witness != _readWitness)
            return -1;
        *outValue = _readValue;
        return 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetId(nint pointer) => 606060;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static long StandInGetWealth(nint pointer)
    {
        _wealthCalls += 1;
        return _wealthRaw;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInSetWealth(nint pointer, double value)
    {
        _setWealthCalls += 1;
        _setWealthValue = value;
    }

    /// <summary>The generated path, by value: the fields a character surface is read through - Age, the raw Piety and Prestige rows, the treasury field and IsValid, plus the runtime id.</summary>
    private static void CheckGeneratedPath()
    {
        // member, the generated row index, the manifest witness, the value the row answers
        (string Member, int Row, int Witness, long Answer)[] rows =
        {
            ("Age", Character.kAge, ManifestWitness("Character", "Age"), 42),
            ("PietyMilli", Character.kPietyMilli, ManifestWitness("Character", "PietyMilli"), 2858),
            ("PrestigeMilli", Character.kPrestigeMilli, ManifestWitness("Character", "PrestigeMilli"), 3979),
            ("ScoreMilli", Character.kScoreMilli, ManifestWitness("Character", "ScoreMilli"), 5000),
            ("WealthQ15", Character.kWealthQ15, ManifestWitness("Character", "WealthQ15"), 100L << 15),
            ("IsValid", Character.kIsValid, ManifestWitness("Character", "IsValid"), 1),
            ("Id", Character.kId, ManifestWitness("Character", "Id"), 606060),
        };

        bool witnessed = true;
        foreach ((string member, int row, int witness, _) in rows)
            witnessed &= member.Length > 0 && row >= 0 && witness > 0;
        Check(witnessed, "every generated row this check reads has a row index and a manifest witness");
        if (!witnessed)
            return;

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

        var table = new Ck2NetRuntime.Table
        {
            Version = Ck2NetRuntime.Version,
            GetId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetId,
            GetWealth = (delegate* unmanaged[Cdecl]<nint, long>)&StandInGetWealth,
            SetWealth = (delegate* unmanaged[Cdecl]<nint, double, void>)&StandInSetWealth,
            BaseRead = (delegate* unmanaged[Cdecl]<nint, int, int, int, long*, int>)&StandInBaseRead,
        };
        int bound = Ck2NetRuntime.Rebind((nint)(&table));
        Check(bound == Ck2NetRuntime.BindOk, "the generated-path stand-in binds (result " + bound + ")");
        if (bound == Ck2NetRuntime.BindOk)
        {
            Character me = Ck2NetRuntime.FromPointer(606060);
            foreach ((string member, int row, int witness, long answer) in rows)
            {
                ArmRead(row, witness, answer);
                long read = ReadGenerated(me, member);
                Check(read == answer && _readCalls == 1 && _readLastMember == row &&
                    _readLastWitness == witness,
                    "Character." + member + " reads its generated row through BaseRead (" + read +
                    ", row " + _readLastMember + ", witness " + _readLastWitness + ")");
            }

            _wealthCalls = 0;
            _wealthRaw = 409600; // 12.5 gold in Q15
            double wealth = me.Wealth;
            Check(wealth == 12.5 && _wealthCalls == 1,
                "Character.Wealth reads the raw Q15 treasury over 0x8000: 409600 is exactly 12.5");
            _wealthRaw = 404537344; // 12345.5 gold in Q15
            wealth = me.Wealth;
            Check(wealth == 12345.5,
                "Character.Wealth answers a fraction above 12345 exactly (" + wealth + ")");
            _setWealthCalls = 0;
            _setWealthValue = 0;
            me.Wealth = 75.5;
            Check(_setWealthCalls == 1 && _setWealthValue == 75.5,
                "me.Wealth = 75.5 is one SetWealth call carrying the double, not a field write");

            ArmRead(Character.kPrestigeMilli, ManifestWitness("Character", "PrestigeMilli"), 3979);
            Check(me.Age == int.MinValue,
                "Character.Age refuses a row whose witness is not its own: the row is bound, not a constant");
        }

        if (hadPrevious)
        {
            Ck2NetRuntime.Table back = previous;
            Ck2NetRuntime.Rebind((nint)(&back));
        }

        CheckGetterAndRefusingSetter(typeof(Character), "Age", typeof(int));
        CheckGeneratedSetters();
    }

    /// <summary>The setter proof: me.PietyMilli = me.PietyMilli + 10 is an assignment, so the stand-in field must read back 1010, and the script-unit members convert both ways at the same record. 0x140591130#L71-L78</summary>
    private static void CheckGeneratedSetters()
    {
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

        var table = new Ck2NetRuntime.Table
        {
            Version = Ck2NetRuntime.Version,
            GetId = (delegate* unmanaged[Cdecl]<nint, int>)&StandInGetId,
            BaseRead = (delegate* unmanaged[Cdecl]<nint, int, int, int, long*, int>)&StandInBaseRead,
            BaseWrite = (delegate* unmanaged[Cdecl]<nint, int, int, int, long, int>)&StandInBaseWrite,
        };
        int bound = Ck2NetRuntime.Rebind((nint)(&table));
        Check(bound == Ck2NetRuntime.BindOk, "the setter stand-in binds (result " + bound + ")");
        if (bound == Ck2NetRuntime.BindOk)
        {
            Character me = Ck2NetRuntime.FromPointer(606060);
            _setterMode = true;
            _writerWrites = true;
            _refuseMartialRead = false;
            _pietyField = 1000;
            _prestigeField = 150000;
            _martialField = 30;

            _writeCalls = 0;
            me.PietyMilli = me.PietyMilli + 10;
            Check(me.PietyMilli == 1010 && _writeCalls == 1 && _writeMember == Character.kPietyMilli &&
                _writeValue == 1010,
                "me.PietyMilli = me.PietyMilli + 10 is an assignment: the field reads back 1010 (wrote " +
                _writeValue + ")");
            Check(me.TrySetPietyMilli(999) && me.PietyMilli == 999,
                "TrySetPietyMilli is the same assignment and lands 999");
            me.TrySetPietyMilli(1200);
            Check(me.PietyMilli == 1200, "TrySetPietyMilli 1200 lands 1200");

            _pietyField = 1000;
            Check(me.Piety == 1f,
                "Character.Piety reads 1000 stored thousandths as 1");
            me.Piety = 0.25f;
            Check(_writeMember == Character.kPietyMilli && _writeValue == 250 && me.Piety == 0.25f,
                "me.Piety = 0.25 stores 250 thousandths and reads back 0.25 (wrote " + _writeValue + ")");

            Check(me.Prestige == 150f,
                "Character.Prestige reads the stand-in's 150000 thousandths as 150");
            _writeCalls = 0;
            me.Prestige = 150f;
            Check(_writeCalls == 1 && _writeMember == Character.kPrestigeMilli && _writeValue == 150000 &&
                me.Prestige == 150f,
                "me.Prestige = 150 leaves the stand-in at 150000 thousandths and reads back 150 (wrote " +
                _writeValue + ")");

            _writeCalls = 0;
            Check(me.Fertility == 5 && me.FertilityMilli == 5000,
                "Character.Fertility reads the stand-in's 5000 thousandths as 5, and FertilityMilli answers 5000");
            Check(me.Health == 5 && me.HealthMilli == 5000,
                "Character.Health reads the stand-in's 5000 thousandths as 5, and HealthMilli answers 5000");
            Check(me.Score == 5 && me.ScoreMilli == 5000,
                "Character.Score reads the stand-in's 5000 thousandths as 5, and ScoreMilli answers 5000");
            _fertilityField = 750;
            Check(me.Fertility == 0.75,
                "Character.Fertility is not rounded: 750 thousandths reads 0.75 (" + me.Fertility + ")");
            _scoreField = 750;
            Check(me.Score == 0.75,
                "Character.Score is not rounded: 750 thousandths reads 0.75 (" + me.Score + ")");
            Check(_writeCalls == 0,
                "neither effective slot nor Score is written by a read");

            _martialField = 30;
            _writeCalls = 0;
            me.BaseMartial = (sbyte)40;
            Check(me.BaseMartial == 40 && _writeValue == 10 && _writeWitness == 0,
                "the set=do placeholder sends value - current (10) and the field reads back 40");
            Check(me.TrySetBaseMartial((sbyte)120) && me.BaseMartial == 100,
                "a clamped request leaves the getter as the truth (100)");

            _writeCalls = 0;
            _refuseMartialRead = true;
            bool refused = me.TrySetBaseMartial((sbyte)50);
            Check(!refused && _writeCalls == 0,
                "a failed getter read refuses the write and calls BaseWrite zero times");
            _refuseMartialRead = false;

            // The raw refusal path still answers false when the host refuses the store.
            _writerWrites = false;
            _writeCalls = 0;
            Check(!me.TrySetPietyMilli(7) && _writeCalls == 1,
                "a refused raw store answers false");
            _writerWrites = true;
        }

        _setterMode = false;
        if (hadPrevious)
        {
            Ck2NetRuntime.Table back = previous;
            Ck2NetRuntime.Rebind((nint)(&back));
        }
    }

    private static void ArmRead(int member, int witness, long value)
    {
        _readMember = member;
        _readWitness = witness;
        _readValue = value;
        _readCalls = 0;
        _readLastMember = -1;
        _readLastWitness = -1;
    }

    private static long ReadGenerated(Character me, string member) => member switch
    {
        "Age" => me.Age,
        "PietyMilli" => me.PietyMilli,
        "PrestigeMilli" => me.PrestigeMilli,
        "ScoreMilli" => me.ScoreMilli,
        "WealthQ15" => me.WealthQ15,
        "IsValid" => me.IsValid ? 1 : 0,
        "Id" => me.Id,
        _ => long.MinValue,
    };

    /// <summary>A public property of the shape, or a public method of it.</summary>
    private static void CheckShape(Type type, string name, Type shape, string key,
        params Type[] parameters)
    {
        PropertyInfo? property = parameters.Length == 0 ? type.GetProperty(name, Declared) : null;
        MethodInfo[] overloads = property is null
            ? type.GetMethods(Declared).Where(candidate => candidate.Name == name).ToArray()
            : Array.Empty<MethodInfo>();
        MethodInfo? method = overloads.FirstOrDefault(candidate =>
            candidate.IsPublic && candidate.ReturnType == shape &&
            candidate.GetParameters().Select(parameter => parameter.ParameterType)
                .SequenceEqual(parameters));
        bool ok = property is not null
            ? property.PropertyType == shape && property.GetMethod is { IsPublic: true }
            : method is not null;
        string shown = property is not null
            ? property.PropertyType.Name
            : method is not null ? Signature(method)
            : overloads.Length > 0
                ? "no " + shape.Name + "(" + string.Join(", ", parameters.Select(t => t.Name)) +
                  "); found " + string.Join(" / ", overloads.Select(Signature))
                : "missing";
        Console.WriteLine("  " + (ok ? "ok   " : "FAIL ") + " " + type.Name + "." + name +
            " carries '" + key + "' : " + shown);
        if (!ok)
            _failures++;
    }

    private static string Signature(MethodInfo method) =>
        method.ReturnType.Name + "(" +
        string.Join(", ", method.GetParameters().Select(parameter => parameter.ParameterType.Name)) +
        ")";
}
