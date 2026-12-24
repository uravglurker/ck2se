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

internal static unsafe partial class BaseSelfTest
{
    private static bool _previousHostValid;
    private static bool _writerBound;
    private static bool _writerWrites;
    private static bool _setterMode;
    private static long _pietyField = 1000;
    private static long _martialField = 30;
    private static long _fertilityField = 5000;
    private static long _healthField = 5000;
    private static long _scoreField = 5000;
    private static bool _refuseMartialRead;
    private static int _writeCalls;
    private static int _writeMember;
    private static int _writeWitness;
    private static long _writeValue;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInBaseWrite(nint pointer, int entity, int member, int witness, long value)
    {
        _writeCalls += 1;
        _writeMember = member;
        _writeWitness = witness;
        _writeValue = value;
        if (!_writerWrites)
            return -1;
        if (_setterMode && entity == Character.kEntityCharacter)
        {
            if (member == Character.kPietyMilli)
            {
                _pietyField = value;
                return 1;
            }
            if (member == Character.kPrestigeMilli)
            {
                _prestigeField = value;
                return 1;
            }
            if (member == Character.kBaseMartial)
            {
                long next = _martialField + value;
                _martialField = next < 0 ? 0 : next > 100 ? 100 : next;
                return 1;
            }
        }
        return 1;
    }

    private static void BindStandInWriter(bool writes)
    {
        if (!_writerBound)
        {
            try
            {
                _previousHost = Ck2NetRuntime.Host;
                _previousHostValid = true;
            }
            catch (InvalidOperationException)
            {
            }
            var table = new Ck2NetRuntime.Table
            {
                Version = Ck2NetRuntime.Version,
                BaseWrite = (delegate* unmanaged[Cdecl]<nint, int, int, int, long, int>)&StandInBaseWrite,
            };
            Ck2NetRuntime.Rebind((nint)(&table));
            _writerBound = true;
        }
        _writerWrites = writes;
    }

    private static void RestoreHost()
    {
        if (!_previousHostValid)
            return;
        Ck2NetRuntime.Table table = _previousHost;
        Ck2NetRuntime.Rebind((nint)(&table));
    }

    /// <summary>The manifest's set op for one member, read from the file the native table is generated from.</summary>
    private static string ManifestSetOp(string baseName, string memberName)
    {
        foreach (string line in File.ReadLines(ImagePaths.MembersManifest))
        {
            string[] parts = line.Split(',', 12);
            if (parts.Length < 11 || parts[1] != baseName || parts[2] != memberName)
                continue;
            return parts[10];
        }
        return "";
    }

    /// <summary>The manifest's path column for one member.</summary>
    private static string ManifestPath(string baseName, string memberName)
    {
        foreach (string line in File.ReadLines(ImagePaths.MembersManifest))
        {
            string[] parts = line.Split(',', 12);
            if (parts.Length < 11 || parts[1] != baseName || parts[2] != memberName)
                continue;
            return parts[8];
        }
        return "";
    }

    /// <summary>The manifest's get_witness for one member: the row's identity, the number the generated getter inlines and the stand-in compares. -1 when the row is absent.</summary>
    private static int ManifestWitness(string baseName, string memberName)
    {
        foreach (string line in File.ReadLines(ImagePaths.MembersManifest))
        {
            string[] parts = line.Split(',', 15);
            if (parts.Length < 14 || parts[1] != baseName || parts[2] != memberName)
                continue;
            return int.TryParse(parts[13], NumberStyles.Integer, CultureInfo.InvariantCulture,
                out int witness) ? witness : -1;
        }
        return -1;
    }

    /// <summary>character+0xb8 is a packed date (year*365 + day), not a year, so YearOfBirth unpacks it. 0x1400B27C0</summary>
    private static void CheckYearOfBirthPath()
    {
        string path = ManifestPath("Character", "YearOfBirth");
        bool ok = path == "@0xb8:i32%year";
        Console.WriteLine("  " + (ok ? "ok   " : "FAIL ") + " Character.YearOfBirth path : " +
            (path == "" ? "missing" : path));
        if (!ok)
            _failures++;
    }

    private static void CheckReadOnly(Type type, string name, Type expected)
    {
        PropertyInfo? property = type.GetProperty(name, Declared);
        bool exists = property is not null;
        bool get = property?.GetMethod is { IsPublic: true };
        bool set = property?.SetMethod is { IsPublic: true };
        bool typed = property is not null && property.PropertyType == expected;
        Console.WriteLine("  " + (exists && get && !set && typed ? "ok   " : "FAIL ") + " " + type.Name + "." + name + " : " +
            (property is null ? "missing" : property.PropertyType.Name + " [" + (get ? "get" : "-") + "; " + (set ? "set" : "-") + "]"));
        if (!exists || !get || set || !typed)
            _failures++;
    }

    /// <summary>The event family: the census's 61 event keys and its structural sub-keys are members of Event, an option is its own block (EventOption).</summary>
    private static void CheckEventFamily()
    {
        foreach (string name in new[]
        {
            "Id", "Title", "Desc", "Trigger", "Immediate", "MeanTimeToHappen", "Options",
            "Border", "Background", "Window", "Sound", "Picture", "MinAge", "MaxAge", "Gender",
            "IsTriggeredOnly", "HideWindow", "HideFrom", "ShowRoot", "Major", "Ai", "Notification",
            "OnlyRulers", "OnlyIndependent", "OnlyPlayable", "OnlyCapable", "Prisoner", "War",
            "IsFriendly", "IsHostile", "IsMarried", "IsSick", "IsPatrician", "IsInSociety",
            "Friends", "Rivals", "HasJobTitle", "HasDlc", "LacksDlc", "HasCharacterFlag", "HasFlag",
            "HasGlobalFlag", "Religion", "ReligionGroup", "Culture", "CultureGroup",
            "MeanTimeToHappenMonths", "MeanTimeToHappenDays", "MeanTimeToHappenYears",
            "MeanTimeToHappenFactor", "MeanTimeToHappenModifier",
            "WeightMultiplierMonths", "WeightMultiplierDays", "WeightMultiplierYears",
            "WeightMultiplierFactor", "WeightMultiplierModifier",
            "Offmap", "DescEntries", "TitleEntries", "PictureEntries",
        })
        {
            CheckProperty(typeof(Event), name);
        }

        foreach (string name in new[]
        {
            "Text", "Trigger", "AiChance", "Effect",
            "TooltipInfoModifier", "TooltipInfoCustom", "OriginalRecipientOnly",
        })
        {
            CheckProperty(typeof(EventOption), name);
        }
        Check(typeof(EventOption).GetProperty("AiChance", Declared)?.PropertyType == typeof(DecisionScore),
            "EventOption.AiChance is the same weighted DecisionScore block as the decision's ai_will_do");
        Check(typeof(EventOption).GetMember("TooltipInfo", Declared).Length == 0,
            "EventOption.TooltipInfo is deferred: no member that does nothing");

        foreach (string name in new[]
        {
            "After", "MajorTrigger", "FailTriggerEffect", "Portrait", "QuestTarget",
        })
        {
            Check(typeof(Event).GetMember(name, Declared).Length == 0,
                "Event." + name + " is deferred: the host has no builder, so no member is exposed");
        }
        Check(typeof(Event).GetProperty("Immediate", Declared)?.PropertyType == typeof(Action<Character>),
            "Event.Immediate is an effect body: the textless container at event+0xe0 runs it before the options");

        var e = new Event("my_event");
        e.Title = "my_event_title";
        e.Desc = "my_event_desc";
        e.Border = "GFX_event_normal_frame_religion";
        e.IsTriggeredOnly = true;
        e.HideWindow = true;
        e.MinAge = 16;
        e.OnlyCapable = true;
        e.Gender = EventGender.Women;
        e.Religion = "catholic";
        e.Trigger = me => me.Wealth > 100;
        e.Immediate = me => me.SetFlag("my_event_immediate");
        e.MeanTimeToHappen.Months = 240;
        e.MeanTimeToHappenModifier.Add(new EventTimeModifier { Factor = 0.95f });
        e.Option(o =>
        {
            o.Text = "my_event_ok";
            o.Effect = me => me.SetFlag("my_event_paid");
            o.AiChance.Factor = 1.5f;
            o.AiChance.Trigger = me => me.IsLanded;
            o.AiChance.Modifier.Add(new EventTimeModifier { Factor = 500f });
        });

        Check(e.Name == "my_event", "Event keeps the name the host files it under");
        Check(e.Title == "my_event_title" && Recorded(e, "title") is "my_event_title",
            "Event.Title records the loc key under 'title'");
        Check(e.Desc == "my_event_desc", "Event.Desc records the loc key under 'desc'");
        Check(e.Gender == EventGender.Women && Recorded(e, "only_women") is int women && women == 1,
            "Event.Gender is one 2-bit field: Women records only_women = 1");
        Check(Recorded(e, "only_men") is null,
            "Event.Gender never writes only_men for Women: the two spellings are not aliases");
        e.Gender = EventGender.Men;
        Check(e.Gender == EventGender.Men && Recorded(e, "only_men") is int men && men == 0,
            "Event.Gender: Men records only_men = 0, the value that clears both bits");
        bool bothRefused = !e.TrySetGender(EventGender.Both);
        e.Gender = EventGender.Both;
        Check(bothRefused && e.Gender == EventGender.Men,
            "Event.Gender refuses Both: no key writes it, it is the ctor default");
        e.Gender = EventGender.Women;
        Check(e.MeanTimeToHappen.Months == 240 && Recorded(e, "mean_time_to_happen.months") is int months && months == 240,
            "MeanTimeToHappen.Months records the dotted key the block parser reads");
        Check(e.MeanTimeToHappenModifier.Count == 1 && e.MeanTimeToHappenModifier[0].Factor == 0.95f,
            "the modifier list is a hand collection of weighted entries");
        Check(e.WeightMultiplier.Factor == 0f && e.Options.Count == 1 && e.Options[0].Text == "my_event_ok",
            "Options holds the option block the mod appended");
        Check(e.Options[0].AiChance.Factor == 1.5f && e.Options[0].AiChance.Modifier.Count == 1,
            "AiChance carries a 1.0-scale factor and its own modifier list");
        e.TitleEntries.Add(new EventTextEntry { Trigger = null, Text = "my_event_title_alt" });
        e.DescEntries.Add(new EventTextEntry { Text = "my_event_desc_alt" });
        e.PictureEntries.Add(new EventTextEntry { Picture = "GFX_event_picture_alt" });
        Check(e.TitleEntries.Count == 1 && e.TitleEntries[0].Text == "my_event_title_alt" &&
            e.DescEntries.Count == 1 && e.PictureEntries.Count == 1,
            "Title/Desc/Picture also carry the weighted 0xd0 entry list, beside the loc-key shorthand");
        Check(e.Trigger is not null,
            "a clause is a typed delegate, not text");
        Check(e.Immediate is not null,
            "an immediate is an effect body the definition holds, not a recorded value");
        Check(!e.TrySetId("NS.1") && e.Id == string.Empty,
            "Event.Id is hand and refuses: the loader assigns the id");
    }

    /// <summary>The decision family. members.csv has 31 decision rows: 29 census keys (including the &lt;any other key&gt; fallback), the identity Id, and Section.</summary>
    private static void CheckDecisionFamily()
    {
        foreach (string name in new[]
        {
            "Id", "Potential", "Allow", "Effect", "Ai", "AiWillDo", "RevokeAllowed",
            "AiCheckInterval", "OnlyPlayable", "AiTargetFilter", "IsHighPrio",
            "Filter", "OnlyIndependent", "IsInSociety", "ButtonName", "DiplomacyIcon",
            "OnlyRulers", "ThirdPartyFilter", "ShowThirdPartyPotential",
            "HideInDecisionsList", "IsMercenary", "AiThirdPartyFilter", "ThirdParty",
            "IconReligion",
        })
        {
            CheckProperty(typeof(Decision), name);
        }

        foreach (string name in new[]
        {
            "FromPotential", "ThirdPartyPotential", "ThirdPartyAllow", "ThirdPartyScore",
            "AiAcceptance",
        })
        {
            CheckProperty(typeof(Decision), name);
        }
        Check(typeof(Decision).GetProperty("FromPotential", Declared)?.PropertyType ==
                  typeof(Func<Character, bool>),
            "Decision.FromPotential is the clause body at +0x3a8");
        Check(typeof(Decision).GetProperty("ThirdPartyPotential", Declared)?.PropertyType ==
                  typeof(Func<Character, bool>),
            "Decision.ThirdPartyPotential is the clause body at +0x3b0");
        Check(typeof(Decision).GetProperty("ThirdPartyAllow", Declared)?.PropertyType ==
                  typeof(Func<Character, bool>),
            "Decision.ThirdPartyAllow is the clause body the inline block at +0x3c8 holds");
        Check(typeof(Decision).GetProperty("ThirdPartyScore", Declared)?.PropertyType ==
                  typeof(DecisionScore),
            "Decision.ThirdPartyScore reuses the weighted DecisionScore block, not a second class");
        Check(typeof(Decision).GetProperty("AiAcceptance", Declared)?.PropertyType ==
                  typeof(AcceptanceScore),
            "Decision.AiAcceptance is the weighted block plus its own two fields");
        Check(typeof(AcceptanceScore).GetProperty("YesThreshold", Declared)?.PropertyType ==
                  typeof(int) &&
              typeof(AcceptanceScore).GetProperty("ShowMaybeForHuman", Declared)?.PropertyType ==
                  typeof(bool?),
            "AcceptanceScore carries yes_threshold and show_maybe_for_human");
        Check(typeof(Decision).GetProperty("ThirdParty", Declared)?.PropertyType == typeof(string),
            "Decision.ThirdParty is the word the arm compares (from/root), not a bool");
        Check(typeof(Decision).GetProperty("AiWillDo", Declared)?.PropertyType == typeof(DecisionScore),
            "Decision.AiWillDo is the weighted DecisionScore block, not a float body");

        MethodInfo? fallback = typeof(Decision).GetMethod("Modifier", Declared);
        Check(fallback is not null && fallback.ReturnType == typeof(void),
            "the modifier fallback (any other key) is a hand method");

        var d = new Decision("my_decision");
        d.Potential = me => me.IsLanded;
        d.Allow = me => me.Wealth >= 100;
        d.Effect = me => me.SetFlag("my_decision_taken");
        d.Ai = false;
        d.AiCheckInterval = 24;
        d.OnlyPlayable = true;
        d.Filter = "independent_ruler";
        d.AiWillDo.Factor = 1.5f;
        d.AiWillDo.Trigger = me => me.IsLanded;
        d.RevokeAllowed = me => false;
        d.Modifier("monthly_prestige", 0.5f);
        d.Section = DecisionSection.TargettedDecisions;

        Check(d.Name == "my_decision" && d.Id == "my_decision",
            "a decision's identity is its block key: Name and Id answer it");
        Check(!d.TrySetId("other"), "Decision.Id refuses: the name arrives in the constructor");
        Check(d.Potential is not null && d.Allow is not null && d.Effect is not null,
            "the three clauses are delegates the definition holds");
        Check(d.AiCheckInterval == 24 && d.Filter == "independent_ruler",
            "a scalar and a scope name are recorded bag members");
        Check(Recorded(d, "modifier:monthly_prestige") is float modifier && modifier == 0.5f,
            "the modifier fallback records the name and the value");
        Check(d.Section == DecisionSection.TargettedDecisions && Recorded(d, "section") is int section &&
            section == (int)DecisionSection.TargettedDecisions,
            "Decision.Section records the section token the loader dispatches on");
    }

    /// <summary>A public property with a getter, and a setter unless the member hands out a collection or the shared time block: those are built up through the object they return.</summary>
    private static void CheckProperty(Type type, string name)
    {
        PropertyInfo? property = type.GetProperty(name, Declared);
        bool get = property?.GetMethod is { IsPublic: true };
        bool set = property?.SetMethod is { IsPublic: true };
        bool handed = property is not null &&
            (property.PropertyType.IsGenericType || property.PropertyType == typeof(EventTimeBlock) ||
             property.PropertyType == typeof(DecisionScore));
        Console.WriteLine("  " + (property is not null && get && (set || handed) ? "ok   " : "FAIL ") +
            " " + type.Name + "." + name + " : " +
            (property is null ? "missing" : property.PropertyType.Name + " [" + (get ? "get" : "-") + "; " + (set ? "set" : "-") + "]"));
        if (property is null || !get || (!set && !handed))
            _failures++;
    }

    /// <summary>The derivation the generator emits, before any file is read.</summary>
    private static void CheckLocalisationKeys()
    {
        var trait = new Trait("brave", 3);
        Check(trait.Ordinal == 3, "Trait keeps the ordinal the loader passed");
        Check(trait.Name == "brave", "Trait exposes the script name beside its ordinal");
        Check(trait.Title == "brave", "a trait's title key is the definition name (got '" + trait.Title + "')");
        Check(trait.Description == "brave_desc", "a trait's description key is the name plus the suffix (got '" + trait.Description + "')");

        var artifact = new Artifact("loot_axe");
        Check(artifact.Name == "loot_axe", "an artifact's identity is the registry name");
        Check(artifact.Title == "loot_axe", "an artifact's title key is the definition name (got '" + artifact.Title + "')");
        Check(artifact.Description == "loot_axe_desc", "an artifact's description key is the name plus the suffix (got '" + artifact.Description + "')");
    }

    /// <summary>A Title and a Description are keys, not text: the shipped localisation must carry them.</summary>
    private static void CheckDerivedKeysAgainstShipment()
    {
        string? gameDir = GameDir;
        string directory = gameDir is null ? "" : Path.Combine(gameDir, "localisation");
        if (directory == "" || !Directory.Exists(directory))
        {
            Console.WriteLine(directory == ""
                ? "  skip  the shipped localisation is not checked without CK2_GAME_EXE"
                : "  skip  the shipped localisation is not present at " + directory);
            return;
        }

        var trait = new Trait("brave", 3);
        var artifact = new Artifact("loot_axe");
        foreach (string key in new[] { trait.Title, trait.Description, artifact.Title, artifact.Description })
        {
            string? where = FindKey(directory, key);
            Check(where is not null, "the shipped localisation carries the derived key '" + key + "'" +
                (where is null ? string.Empty : " (" + where + ")"));
        }
    }

    private static string? FindKey(string directory, string key)
    {
        string prefix = key + ";";
        foreach (string file in Directory.EnumerateFiles(directory, "*.csv"))
        {
            int line = 0;
            foreach (string text in File.ReadLines(file, Encoding.Latin1))
            {
                line++;
                if (text.StartsWith(prefix, StringComparison.Ordinal))
                    return Path.GetFileName(file) + "#L" + line;
            }
        }
        return null;
    }

    private static void Check(bool condition, string what)
    {
        if (condition)
        {
            Console.WriteLine("  ok    " + what);
            return;
        }

        _failures++;
        Console.WriteLine("  FAIL  " + what);
    }

    private static int _variableRead = 5000;
    private static int _variableAddValue;
    private static int _variableSetValue;
    private static int _variableCalls;
    private static string? _variableName;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static int StandInGetVariable(nint character, nint name)
    {
        _variableName = Marshal.PtrToStringUTF8(name);
        return _variableRead;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInAddVariable(nint character, nint name, int value)
    {
        _variableName = Marshal.PtrToStringUTF8(name);
        _variableAddValue = value;
        _variableCalls += 1;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void StandInSetVariable(nint character, nint name, int value)
    {
        _variableName = Marshal.PtrToStringUTF8(name);
        _variableSetValue = value;
        _variableCalls += 1;
    }

    /// <summary>The variable members: the store is thousandths on both sides, so a script value of 5 is the raw 5000 and the read answers 5. 0x1405A2330#L85, 0x140C30F30#L42-L48</summary>
    private static void CheckVariableMembers()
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
            GetVariable = (delegate* unmanaged[Cdecl]<nint, nint, int>)&StandInGetVariable,
            AddVariable = (delegate* unmanaged[Cdecl]<nint, nint, int, void>)&StandInAddVariable,
            SetVariable = (delegate* unmanaged[Cdecl]<nint, nint, int, void>)&StandInSetVariable,
        };
        int bound = Ck2NetRuntime.Rebind((nint)(&table));
        Check(bound == Ck2NetRuntime.BindOk, "the variable stand-in binds (result " + bound + ")");
        if (bound == Ck2NetRuntime.BindOk)
        {
            Character me = Ck2NetRuntime.FromPointer(606060);

            _variableRead = 5000;
            Check(me.GetVariable("probe") == 5 && me.GetVariableMilli("probe") == 5000 &&
                _variableName == "probe",
                "a variable holding 5000 thousandths reads as 5, and GetVariableMilli answers the raw 5000");

            _variableRead = 250;
            Check(me.GetVariable("probe") == 0.25,
                "the read is not rounded: 250 thousandths is 0.25");

            _variableCalls = 0;
            me.AddVariable("probe", 5);
            Check(_variableCalls == 1 && _variableAddValue == 5000,
                "me.AddVariable(\"probe\", 5) hands the engine 5000 thousandths (wrote " + _variableAddValue + ")");
            me.AddVariableMilli("probe", 5);
            Check(_variableCalls == 2 && _variableAddValue == 5,
                "AddVariableMilli hands the engine the raw 5 (wrote " + _variableAddValue + ")");

            me.SetVariable("probe", 7.5);
            Check(_variableCalls == 3 && _variableSetValue == 7500,
                "me.SetVariable(\"probe\", 7.5) hands the engine 7500 thousandths (wrote " + _variableSetValue + ")");
            me.SetVariableMilli("probe", 7);
            Check(_variableCalls == 4 && _variableSetValue == 7,
                "SetVariableMilli hands the engine the raw 7 (wrote " + _variableSetValue + ")");

            me.SetVariable("probe", 0.0005);
            Check(_variableSetValue == 1,
                "a value under half a thousandth rounds to 1, the same rule ScriptUnits applies on a write (wrote " +
                _variableSetValue + ")");
        }

        if (hadPrevious)
        {
            Ck2NetRuntime.Table back = previous;
            Ck2NetRuntime.Rebind((nint)(&back));
        }
    }
}
