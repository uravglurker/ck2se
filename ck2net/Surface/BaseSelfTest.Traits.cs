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
    /// <summary>The trait surface: the set is a live span of ids over the character's uint16 vector, and the two mutations are methods that take the name.</summary>
    private static void CheckTraitSurface()
    {
        CheckShape(typeof(Character), "Traits", typeof(TraitSpan), "trait set");
        CheckShape(typeof(Character), "HasTrait", typeof(bool), "trait (predicate)", typeof(string));
        CheckShape(typeof(Character), "AddTrait", typeof(void), "add_trait", typeof(string));
        CheckShape(typeof(Character), "RemoveTrait", typeof(void), "remove_trait", typeof(string));
        CheckShape(typeof(TraitSpan), "ToArray", typeof(int[]), "the snapshot of the set");
        Check(typeof(System.Collections.Generic.IEnumerable<int>).IsAssignableFrom(typeof(TraitSpan)) &&
            typeof(System.Collections.IEnumerable).IsAssignableFrom(typeof(TraitSpan)),
            "TraitSpan is enumerable, so foreach over me.Traits compiles");
    }

    /// <summary>The religion surface: the three faiths, their groups and controls_religion.</summary>
    private static void CheckReligionSurface()
    {
        CheckShape(typeof(Character), "Religion", typeof(ReligionInstance), "religion");
        CheckShape(typeof(Character), "ReligionGroup", typeof(ReligionGroupInstance), "religion_group");
        CheckShape(typeof(Character), "SecretReligion", typeof(ReligionInstance), "secret_religion");
        CheckShape(typeof(Character), "TrueReligion", typeof(ReligionInstance), "true_religion");
        CheckShape(typeof(Character), "SecretReligionGroup", typeof(ReligionGroupInstance),
            "secret_religion_group");
        CheckShape(typeof(Character), "TrueReligionGroup", typeof(ReligionGroupInstance),
            "true_religion_group");
        CheckShape(typeof(Character), "HasReligion", typeof(bool), "religion (predicate)",
            typeof(string));
        CheckShape(typeof(Character), "HasReligionGroup", typeof(bool), "religion_group (predicate)",
            typeof(string));
        CheckShape(typeof(Character), "HasSecretReligionGroup", typeof(bool),
            "secret_religion_group (predicate)", typeof(string));
        CheckShape(typeof(Character), "HasTrueReligionGroup", typeof(bool),
            "true_religion_group (predicate)", typeof(string));
        CheckShape(typeof(Character), "ControlsReligion", typeof(bool), "controls_religion");
        CheckShape(typeof(ReligionInstance), "Id", typeof(int), "the registry ordinal");
        CheckShape(typeof(ReligionInstance), "Name", typeof(string), "the religion's script name");
        CheckShape(typeof(ReligionInstance), "Group", typeof(ReligionGroupInstance),
            "the religion's group at +0x2f8");
        CheckShape(typeof(ReligionGroupInstance), "Name", typeof(string), "the group's script name");
        Check(typeof(ReligionInstance) != typeof(Religion),
            "the live handle is ReligionInstance, not the content definition Religion");
        CheckShape(typeof(Religion), "Name", typeof(string), "the definition's registry key");
    }

    /// <summary>The culture surface: one read member, one predicate taking the script name.</summary>
    private static void CheckCultureSurface()
    {
        CheckShape(typeof(Character), "Culture", typeof(CultureInstance), "culture");
        CheckShape(typeof(Character), "HasCulture", typeof(bool), "culture (predicate)",
            typeof(string));
        CheckShape(typeof(CultureInstance), "Name", typeof(string), "the culture's script name");
        CheckShape(typeof(CultureInstance), "Pointer", typeof(IntPtr), "Tier 3");
        Check(typeof(CultureInstance).IsValueType,
            "CultureInstance is a value handle, not the content definition class Culture");
        CultureInstance empty = default;
        Check(!empty.IsValid && empty.Name == string.Empty && empty.Pointer == IntPtr.Zero,
            "a default CultureInstance is invalid, names nothing and points at nothing");
        bool hasId = false;
        foreach (PropertyInfo property in typeof(CultureInstance).GetProperties())
            hasId |= property.Name == "Id";
        Check(!hasId, "a culture has no registry ordinal, so the handle carries no Id");

        CheckShape(typeof(Character), "CultureGroupInstance", typeof(CultureGroupInstance),
            "culture_group, the group off the culture");
        CheckShape(typeof(Character), "HasCultureGroup", typeof(bool), "culture_group (predicate)",
            typeof(string));
        CheckShape(typeof(CultureGroupInstance), "Name", typeof(string), "the group's script name");
        CheckShape(typeof(CultureGroupInstance), "Pointer", typeof(IntPtr), "Tier 3");
        Check(typeof(CultureGroupInstance) != typeof(Culture),
            "the live group handle is CultureGroupInstance, not the content definition Culture");
        CultureGroupInstance emptyGroup = default;
        Check(!emptyGroup.IsValid && emptyGroup.Name == string.Empty && emptyGroup.Pointer == IntPtr.Zero,
            "a default CultureGroupInstance is invalid, names nothing and points at nothing");
    }

    private static void CheckContentBag()
    {
        var building = new Building("castle");
        building.Holding = HoldingCategory.City;

        bool recorded = false;
        int matches = 0;
        foreach (ContentValue value in building.Values)
        {
            if (value.Field != "holding_type")
                continue;
            matches++;
            recorded = value.Value is int and 1;
        }

        Check(matches == 1 && recorded, "Building.Holding records holding_type as the enum's integer");
        Check(building.Holding == HoldingCategory.City, "Building.Holding reads the recorded value back");
    }

    /// <summary>The modifier block. 0x140C352D0#L21-L22</summary>
    private static void CheckModifierBlock()
    {
        const BindingFlags Publicly = BindingFlags.Public | BindingFlags.Instance | BindingFlags.DeclaredOnly;

        Check(ScriptUnits.FromMilliUnits(150000) == 150.0,
            "ScriptUnits.FromMilliUnits(150000) answers 150.0 exactly, unrounded");
        Check(ScriptUnits.ToMilliUnits(0.25) == 250, "ScriptUnits.ToMilliUnits(0.25) answers 250");

        var empty = new ModifierBlock();
        Check(empty.Learning == 0f && empty.GetMilli(89) == 0 && !empty.TryGet(89, out _),
            "a standalone ModifierBlock reads 0 for an unset slot");
        Check(!empty.TryGet("unset_opinion", out _) && empty["unset_opinion"] == 0f,
            "a standalone ModifierBlock reads 0 for an unset script key");

        var value = new ModifierBlock { Martial = 1f };
        Check(value.GetMilli(85) == 1000,
            "new ModifierBlock { Martial = 1f } stores 1000 at the Martial slot (85)");
        Check(value.Martial == 1f && value.Get("martial") == 1f &&
            value.TryGet("martial", out float martialRead) && martialRead == 1f,
            "a standalone slot reads back what was set");
        Check(value.TryGet(85, out int martialMilli) && martialMilli == 1000,
            "a standalone slot TryGet reads the stored x1000 int");

        value.Health = -0.1f;
        value.MonthlyCharacterPrestige = 0.05f;
        Check(value.GetMilli(91) == -100 && value.GetMilli(41) == 50,
            "a standalone slot stores the engine's x1000 ints, half away from zero");
        Check(value.Health == -0.1f && value.MonthlyCharacterPrestige == 0.05f,
            "a standalone slot reads back in script units");

        value["ambitious_opinion"] = 0.25f;
        Check(value["ambitious_opinion"] == 0.25f &&
            ModifierBlock.ToMilliUnits(value["ambitious_opinion"]) == 250,
            "a script-defined key set through the indexer reads back what was set");
        Check(value.TryGet("ambitious_opinion", out float opinion) && opinion == 0.25f,
            "TryGet reads a set script-defined key");
        value["martial"] = 2f;
        Check(value.GetMilli(85) == 2000,
            "a built-in script key through the indexer writes its engine slot");

        var artifact = new Artifact("loot_axe");
        artifact.Modifiers.Martial = 2f;
        Check(artifact.Modifiers.Martial == 2f, "Artifact.Modifiers.Martial round-trips 2");
        Check(artifact.Modifiers.GetMilli(85) == 2000,
            "a definition builder's recorded slot reads the same x1000 int");
        Check(Recorded(artifact, "martial") is float martial && martial == 2f,
            "Artifact.Modifiers records the script key 'martial' for the loader");
        Check(ModifierBlock.ToMilliUnits(2f) == 2000, "the engine store is x1000: 2 is 2000");

        var trait = new Trait("brave", 3);
        trait.Modifiers.Intrigue = 1f;
        Check(trait.Modifiers.Intrigue == 1f, "Trait.Modifiers.Intrigue round-trips 1");
        Check(Recorded(trait, "martial") is null, "one definition's modifier never records into another's values");

        trait.Modifiers.MonthlyCharacterPrestige = 0.05f;
        Check(ModifierBlock.ToMilliUnits(trait.Modifiers.MonthlyCharacterPrestige) == 50,
            "MonthlyCharacterPrestige is typed and 0.05 reads back as 50 milli-units");
        Check(ModifierBlock.ToMilliUnits(trait.Modifiers.MonthlyCharacterPiety) == 0, "an unset modifier reads 0");

        artifact.Modifiers["horse_archers"] = 1.5f;
        Check(artifact.Modifiers["horse_archers"] == 1.5f, "a script-defined name round-trips through the string accessor");
        Check(Recorded(artifact, "horse_archers") is float nameValue && nameValue == 1.5f,
            "a script-defined name is recorded under its name, not a token id");

        PropertyInfo[] properties = typeof(ModifierBlock).GetProperties(Publicly);
        int builtIn = 0;
        bool accessors = true;
        bool floats = true;
        foreach (PropertyInfo property in properties)
        {
            if (property.GetIndexParameters().Length != 0)
                continue; // the string accessor for the script-defined names
            builtIn += 1;
            accessors &= property.GetMethod is { IsPublic: true } && property.SetMethod is { IsPublic: true };
            floats &= property.PropertyType == typeof(float);
        }

        Check(builtIn == 191, "ModifierBlock declares the 191 built-in slots (" + builtIn + ")");
        Check(accessors && floats, "every built-in modifier has a public float getter and setter");
        foreach (string name in new[] { "MonthlyCharacterPrestige", "MonthlyCharacterPiety" })
        {
            PropertyInfo? property = typeof(ModifierBlock).GetProperty(name, Publicly);
            Check(property is not null && property.PropertyType == typeof(float) &&
                property.GetMethod is { IsPublic: true } && property.SetMethod is { IsPublic: true },
                "ModifierBlock." + name + " is a typed get/set member");
        }

        Check(typeof(Mercenary).GetProperty("Modifiers", Publicly) is null,
            "a kind without the vocabulary has no Modifiers member (Mercenary)");
    }

    /// <summary>The last value a definition recorded under a script key, or null.</summary>
    private static object? Recorded(ContentDefinition definition, string field)
    {
        object? answer = null;
        foreach (ContentValue value in definition.Values)
        {
            if (string.Equals(value.Field, field, StringComparison.Ordinal))
                answer = value.Value;
        }
        return answer;
    }

    /// <summary>The hand-count pair on every entity type: the generated kExpectedHandMembers is the manifest's hand-row count and the hand kHandMembers is what the hand partial declares.</summary>
    private static void CheckHandCounts()
    {
        Assembly assembly = typeof(Character).Assembly;
        int entities = 0;
        foreach (Type type in assembly.GetTypes())
        {
            FieldInfo? expected = type.GetField("kExpectedHandMembers", Declared);
            if (expected is null)
                continue;
            entities += 1;
            FieldInfo? hand = type.GetField("kHandMembers", Declared);
            if (hand is null)
            {
                Check(false, type.Name + " declares both kExpectedHandMembers and kHandMembers");
                continue;
            }
            int expectedCount = (int)expected.GetRawConstantValue()!;
            int handCount = (int)hand.GetRawConstantValue()!;
            Check(expectedCount == handCount, type.Name + " hand count " + handCount + " matches the generated " + expectedCount);
            FieldInfo? names = type.GetField("kHandMemberNames", Declared);
            if (names is null)
            {
                Check(false, type.Name + " carries the generated kHandMemberNames list");
                continue;
            }
            string[] handNames = (string[]?)names.GetValue(null) ?? Array.Empty<string>();
            if (typeof(ContentDefinition).IsAssignableFrom(type))
            {
                Check(handNames.Length == expectedCount,
                    type.Name + " kHandMemberNames has " + handNames.Length + " name(s), the manifest's " + expectedCount);
            }
            foreach (string name in handNames)
            {
                Check(type.GetMember(name, Declared).Length > 0,
                    type.Name + "." + name + " is declared by the hand partial (the manifest names it hand)");
            }
        }
        Check(entities == 66, "the assembly declares 66 entity types with a hand-count pair (" + entities + ")");
    }

    /// <summary>The identity each kind's bases.csv row declares, as a public read-only member: Id is the seeded runtime id, Name the registry key.</summary>
    private static void CheckIdentitySurface()
    {
        CheckGetterAndRefusingSetter(typeof(Character), "Id", typeof(int));
        CheckReadOnly(typeof(Artifact), "Name", typeof(string));
        CheckReadOnly(typeof(Artifact), "Title", typeof(string));
        CheckReadOnly(typeof(Artifact), "Description", typeof(string));
        CheckReadOnly(typeof(Bloodline), "Name", typeof(string));
        CheckReadOnly(typeof(Bloodline), "Title", typeof(string));
        CheckReadOnly(typeof(Bloodline), "Description", typeof(string));
        CheckReadOnly(typeof(Building), "Name", typeof(string));
        CheckReadOnly(typeof(Building), "Title", typeof(string));
        CheckReadOnly(typeof(Building), "Description", typeof(string));
        CheckReadOnly(typeof(Trait), "Ordinal", typeof(int));
        CheckReadOnly(typeof(Trait), "Name", typeof(string));
        CheckReadOnly(typeof(Trait), "Title", typeof(string));
        CheckReadOnly(typeof(Trait), "Description", typeof(string));
        CheckReadOnly(typeof(GameRule), "Name", typeof(string));
        CheckReadOnly(typeof(GameRule), "Title", typeof(string));
        CheckReadOnly(typeof(OffmapPower), "Title", typeof(string));
        CheckReadOnly(typeof(Event), "Name", typeof(string));
        CheckReadOnly(typeof(Decision), "Name", typeof(string));
    }

    /// <summary>The runtime identity keeps its manifest member: Character.Id is generated from the seeds.csv row.</summary>
    private static void CheckGetterAndRefusingSetter(Type type, string name, Type expected)
    {
        PropertyInfo? property = type.GetProperty(name, Declared);
        MethodInfo? refuse = type.GetMethod("TrySet" + name, Declared);
        bool exists = property is not null;
        bool get = property?.GetMethod is { IsPublic: true };
        bool typed = property is not null && property.PropertyType == expected;
        bool refuses = refuse is not null && refuse.ReturnType == typeof(bool);
        bool manifestRefuses = refuses && ManifestSetOp(type.Name, name) == "refuse";
        bool calledRefusal = false;
        bool calledStore = false;
        if (refuses && type == typeof(Character))
        {
            object handle = Activator.CreateInstance(type)!;
            BindStandInWriter(writes: false);
            calledRefusal = refuse!.Invoke(handle, new object[] { 1 }) is false;
            _writerWrites = true;
            calledStore = refuse.Invoke(handle, new object[] { 1 }) is true;
            _writerWrites = false;
        }
        bool ok = exists && get && typed && refuses && manifestRefuses && calledRefusal && calledStore;
        Console.WriteLine("  " + (ok ? "ok   " : "FAIL ") + " " + type.Name + "." + name + " : " +
            (property is null ? "missing"
                : property.PropertyType.Name + " [get; " + (refuses ? "TrySet" : "no TrySet") +
                  "; manifest set=" + (manifestRefuses ? "refuse" : "NOT refuse") +
                  "; called: " + (calledRefusal ? "false" : "not false") + " refusing, " +
                  (calledStore ? "true" : "not true") + " writing]"));
        if (!ok)
            _failures++;
    }

    private static Ck2NetRuntime.Table _previousHost;
}
