using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using Ck2se.Tools;

namespace Ck2se.ToolsTests;

internal sealed class Fixture : IDisposable
{
    public string Root { get; }
    public string Api { get; }
    public string Native { get; }
    public BaseTypesPaths Paths { get; }

    public Fixture(string root, string api, string native, BaseTypesPaths paths)
    {
        Root = root;
        Api = api;
        Native = native;
        Paths = paths;
    }

    public void Dispose()
    {
        Directory.Delete(Root, true);
    }
}

internal static class BaseTypesTests
{
    private static readonly Row Row7 = new("test.csv", 7, new Dictionary<string, string>(StringComparer.Ordinal));

    private const string ModifiersHeader = "entity,base,key,member,slot,token_id,value_kind,cover,locator,note\n";

    private const string Bases =
        "entity,base,shape,engine_class,content_kind,save,save_evidence,size,id_offset,producer,locator,status,note,identity,identity_type,identity_evidence,loc_title,loc_description,loc_evidence,surface_note\n" +
        "character,Character,handle-struct,CCharacter,,,,0x1ec,0x14,scope-link,loc,proved,note,,,,,,,fixture: the seeded id row is not in this fixture\n" +
        "title,Title,handle-struct,,,,,0,,scope-link,loc,proved,note,,,,,,,no runtime id offset is recorded\n" +
        "building,Building,definition-class,,buildings,both,fixture:save,0x7a8,0x460,loader,loc,proved,note,Name,string,game:common/buildings/00_buildings.txt#L19,{name},{name}_desc,game:localisation/v1_10.csv#L1302,\n";

    private const string WithId =
        "entity,base,member,script,token_id,source,cs_type,default,path,get,set,access,status,get_witness,set_witness,locator,exemption,set_reason,note,alias\n" +
        "character,Character,Id,id,9,runtime,int,,@0x1c:i32,raw,refuse,get+set,proved,1,0,loc,,identity,note,\n";

    private const string Members =
        "entity,base,member,script,token_id,source,cs_type,default,path,get,set,access,status,get_witness,set_witness,locator,exemption,set_reason,note,alias\n" +
        "character,Character,Age,age,1,runtime,int,,@0x14:i32,raw,refuse,get+set,proved,1,0,loc,,write-none,note,\n" +
        "title,Title,Liege,liege,2,runtime,,,,hand,refuse,hand,hand,2,0,loc,scope-link,no-mutator,note,\n" +
        "building,Building,Holding,holding_type,0,content,HoldingCategory,0,@0x480:enum,bag,bag,get+set,proved,3,0,loc,,,note,\n";

    private const string SharedHeader = "entity,base,member,script,token_id,source,cs_type,default,path,get,set,access,status,get_witness,set_witness,locator,exemption,set_reason,note,alias";

    private const string FieldsHeader = "kind,script,unit\n";

    private static string ContentMemberRow(string member, string script, string csType, string path, string locator = "loc")
    {
        return "building,Building," + member + "," + script + ",0,content," + csType + ",," + path +
               ",bag,bag,get+set,proved,3,0," + locator + ",,,note,\n";
    }

    private static string SharedRow(string member, string script, string token, string csType, string path, string alias)
    {
        return "character,Character," + member + "," + script + "," + token + ",runtime," + csType + ",," + path +
               ",raw,refuse,get+set,proved," + token + ",0,loc,,write-none,note," + alias + "\n";
    }

    private static Fixture MakeFixture(
        string? bases = null,
        string? members = null,
        string? fields = null,
        string? modifiers = null,
        string? kinds = null,
        string? dispatch = null,
        string? nativeKeys = null)
    {
        string root = Temp.Dir("ck2basegen-");
        string gen = Path.Combine(root, "gen");
        string api = Path.Combine(root, "api");
        string native = Path.Combine(root, "native");
        Directory.CreateDirectory(gen);
        Directory.CreateDirectory(api);
        Directory.CreateDirectory(native);
        string repo = ToolCommon.FindRepoRoot();
        var paths = new BaseTypesPaths
        {
            Bases = Path.Combine(gen, "bases.csv"),
            Members = Path.Combine(gen, "members.csv"),
            Enums = Path.Combine(gen, "enums.csv"),
            Modifiers = Path.Combine(gen, "modifier-keys.csv"),
            ContentEnums = Path.Combine(repo, "ck2net", "gen", "enums.csv"),
            Kinds = Path.Combine(gen, "kinds.csv"),
            Ck2al = Path.Combine(gen, "ck2al-manifest.csv"),
            Fields = Path.Combine(gen, "fields.csv"),
        };
        Temp.Write(paths.Bases, bases ?? Bases);
        Temp.Write(paths.Members, members ?? Members);
        Temp.Write(paths.Enums, "enum,name,value,locator,status\n");
        Temp.Write(paths.Fields, fields ?? "");
        Temp.Write(paths.Modifiers, modifiers ?? ModifiersHeader);
        Temp.Write(paths.Kinds, kinds ?? "kind,family,save\nbuilding,buildings,both\n");
        Temp.Write(paths.Ck2al, "id,entry\n1,0x1\n2,0x2\n3,0x3\n");
        if (dispatch != null)
        {
            paths.Dispatch = Path.Combine(gen, "key-dispatch.csv");
            Temp.Write(paths.Dispatch, dispatch);
        }

        if (nativeKeys != null)
        {
            paths.NativeKeys = Path.Combine(gen, "native-keys.csv");
            Temp.Write(paths.NativeKeys, nativeKeys);
        }

        return new Fixture(root, api, native, paths);
    }

    private static BaseTypesResult BuildTemp(Fixture fixture, string? provenanceCsOutOverride = null)
    {
        return GenBaseTypes.Build(new BaseTypesOptions
        {
            Root = fixture.Root,
            Paths = fixture.Paths,
            OutDir = fixture.Api,
            ProvenanceCsOut = provenanceCsOutOverride ?? Path.Combine(fixture.Api, "Provenance.g.cs"),
            ProvenanceHOut = Path.Combine(fixture.Native, "ck2net_provenance.g.h"),
            EnumsOut = Path.Combine(fixture.Api, "Enums.g.cs"),
            HeaderOut = Path.Combine(fixture.Native, "ck2net_base_table.g.h"),
            CppOut = Path.Combine(fixture.Native, "ck2net_base_table.g.cpp"),
            ModifierHeaderOut = Path.Combine(fixture.Native, "ck2net_modifier_table.g.h"),
        });
    }

    private static string OutputText(BaseTypesResult result, string suffix)
    {
        return result.Outputs.First(output => output.Path.EndsWith(suffix, StringComparison.Ordinal)).Text;
    }

    private static string BuildingText(BaseTypesResult result)
    {
        return OutputText(result, "Building.g.cs");
    }

    private static string ModifierTableCsv(string entity, string baseName, int? drop)
    {
        var lines = new List<string> { "entity,base,key,member,slot,token_id,value_kind,cover,locator,note" };
        for (int slot = 0; slot < 191; slot += 1)
        {
            if (drop == slot)
            {
                continue;
            }

            lines.Add(entity + "," + baseName + ",key_" + slot + ",Key" + slot + "," + slot + "," + (10000 + slot) + ",int,property," +
                      "0x140866BB0#L" + (61 + slot * 5) + ",note");
        }

        lines.Add(entity + "," + baseName + ",horse_archers,,,dynamic,int,string,0x140866BB0#L1,note");
        return string.Join("\n", lines) + "\n";
    }

    private static string WithBuildingSave(string save)
    {
        return Bases.Replace("buildings,both,fixture:save,", "buildings," + save + "," + (save == "" ? "" : "fixture:save") + ",", StringComparison.Ordinal);
    }

    private static string KindsFor(string save)
    {
        return "kind,family,save\n" + "building,buildings," + save + "\n";
    }

    private const string Census =
        "family,block,key,type,slot,parser,locator,status,note\n" +
        "events,-,character_event,block-kind,event+0x1f8 = 0,p,loc,proved,kind\n" +
        "events,(file),namespace,directive,-,p,loc,proved,not an event\n" +
        "events,any event type,title,loc-key list,+0x120,p,loc,proved,key\n" +
        "events,any event type,only_capable,bool,+0x2c2 bit1,p,loc,proved,key\n" +
        "events,any event type,capable_only,bool,+0x2c2 bit1,p,loc,proved,aliased\n" +
        "events,option,option.name,loc-key,option+0x160,p,loc,inferred,key\n" +
        "events,option,option.<any effect key>,effect vocabulary,option+0x100,p,loc,proved,hole\n" +
        "events,desc,desc.text,loc-key,entry+?,p,loc,no-static-answer,list entry\n" +
        "events,desc,desc.trigger,clause,entry+?,p,loc,no-static-answer,list entry\n" +
        "decisions,(file),decisions,block-kind,manager+0x10,p,loc,proved,kind\n" +
        "decisions,any decision section,ai,bool,decision+0x93a,p,loc,proved,key\n" +
        "decisions,any decision section,<any other key>,modifier or trait vocabulary,decision+0x328,p,loc,proved,hole\n";

    private const string DispatchHeader = "key,token_id,dispatch,arm_target_effect\n";
    private const string NativeKeysHeader = "entity,script,token_id,shape,encoding\n";

    private static string PlaceholderMember(string csType, string path, string note = "")
    {
        return SharedHeader + "\n" +
               "character,Character,Age,age,1,runtime,int,,@0x14:i32,raw,refuse,get+set,proved,1,0,loc,,write-none,note,\n" +
               "character,Character,ChangeThing,change_thing,7,runtime," + csType + ",," + path +
               ",raw,do,get+set,proved,2,0,loc,,," + note + ",\n";
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("pascal: lower snake keeps digits and drops empty segments", () =>
        {
            Check.Equal("HasTrait", GenBaseTypesRules.Pascal("has_trait"));
            Check.Equal("NumOfVassals", GenBaseTypesRules.Pascal("num_of_vassals"));
            Check.Equal("Id", GenBaseTypesRules.Pascal("id"));
            Check.Equal("HoldingType", GenBaseTypesRules.Pascal("holding_type"));
            Check.Equal("AB2", GenBaseTypesRules.Pascal("__a__b2"));
        });

        runner.Add("memberName: Pascal, not a keyword, not a reserved name", () =>
        {
            Check.Equal("Age", GenBaseTypesRules.MemberName("Age", Row7));
            Check.Equal("HoldingCategory2", GenBaseTypesRules.MemberName("HoldingCategory2", Row7));
            foreach (string bad in new[] { "age", "_Age", "2Age", "Age-2", "Age Name", "" })
            {
                Check.ThrowsMatch(() => GenBaseTypesRules.MemberName(bad, Row7), "Pascal member name");
            }

            Check.ThrowsMatch(() => GenBaseTypesRules.MemberName("class", Row7), "Pascal member name");
            foreach (string reserved in new[] { "RawPointer", "Base", "Scope", "Pointer", "Equals", "ToString", "GetBag" })
            {
                Check.ThrowsMatch(() => GenBaseTypesRules.MemberName(reserved, Row7), "reserved");
            }
        });

        runner.Add("derivedMember: an empty key is a failure, a normal key is Pascal", () =>
        {
            Check.Equal("IsValid", GenBaseTypesRules.DerivedMember("is_valid", Row7));
            Check.ThrowsMatch(() => GenBaseTypesRules.DerivedMember("___", Row7), "empty member name");
        });

        runner.Add("parsePath: the section 3.4 grammar", () =>
        {
            ParsedPath age = GenBaseTypesRules.ParsePath("@0x1ca:u16", Row7);
            Check.Equal("u16", age.Terminal);
            Check.Equal<long?>(null, age.Mask);
            Check.Equal("add,load", string.Join(",", age.Steps.Select(step => step.Kind)));
            Check.Equal(0x1caL, age.Steps[0].Operand);

            ParsedPath prestige = GenBaseTypesRules.ParsePath("@0x28*@0x1a4:i32", Row7);
            Check.Equal("i32", prestige.Terminal);
            Check.Equal("add,deref,add,load", string.Join(",", prestige.Steps.Select(step => step.Kind)));

            ParsedPath valid = GenBaseTypesRules.ParsePath("@0x1e9:u8&2", Row7);
            Check.Equal(2L, valid.Mask);
            Check.Equal("add,load,mask", string.Join(",", valid.Steps.Select(step => step.Kind)));

            ParsedPath call = GenBaseTypesRules.ParsePath("call:123@0x10:i64", Row7);
            Check.Equal("call", call.Steps[0].Kind);
            Check.Equal(123L, call.Steps[0].Call);

            ParsedPath none = GenBaseTypesRules.ParsePath("@0x10:u8&0x80", Row7);
            Check.Equal(0x80L, none.Mask);
        });

        runner.Add("parsePath: refusals name the grammar and the row", () =>
        {
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10", Row7), "no terminal load");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10:u7", Row7), "unknown terminal type");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("&2@0x10:u8", Row7), "mask before the terminal load");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("call:1call:2@0x10:u8", Row7), "at most one call");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10:u8:u16", Row7), "terminal load must end");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10:u8&1&2", Row7), "mask must end the path");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10:u8@0x20", Row7), "terminal load must end");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10" + new string('*', 8) + ":u8", Row7), "cap is 8");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10 !:u8", Row7), "unknown path step");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParsePath("@0x10", Row7), @"test\.csv row 7");
        });

        runner.Add("parseSetOp: raw, call, refuse and bag; none is only for an exempt row", () =>
        {
            Check.Equal("raw", GenBaseTypesRules.ParseSetOp("raw", Row7).Kind);
            Check.Equal("refuse", GenBaseTypesRules.ParseSetOp("refuse", Row7).Kind);
            Check.Equal("bag", GenBaseTypesRules.ParseSetOp("bag", Row7).Kind);
            Check.Equal("hand", GenBaseTypesRules.ParseSetOp("hand", Row7).Kind);
            Check.Equal("none", GenBaseTypesRules.ParseSetOp("none", Row7).Kind);
            OpValue call = GenBaseTypesRules.ParseSetOp("call:19740", Row7);
            Check.Equal("call", call.Kind);
            Check.Equal(19740L, call.Id);
            foreach (string bad in new[] { "write", "call:", "call:0", "call:-1", "set" })
            {
                Check.ThrowsMatch(() => GenBaseTypesRules.ParseSetOp(bad, Row7), "unknown set op|positive");
            }
        });

        runner.Add("parseGetOp: raw, call, bag and hand", () =>
        {
            Check.Equal("raw", GenBaseTypesRules.ParseGetOp("raw", Row7).Kind);
            Check.Equal("bag", GenBaseTypesRules.ParseGetOp("bag", Row7).Kind);
            Check.Equal("hand", GenBaseTypesRules.ParseGetOp("hand", Row7).Kind);
            OpValue call = GenBaseTypesRules.ParseGetOp("call:19872", Row7);
            Check.Equal("call", call.Kind);
            Check.Equal(19872L, call.Id);
            Check.ThrowsMatch(() => GenBaseTypesRules.ParseGetOp("call:0", Row7), "positive");
            Check.ThrowsMatch(() => GenBaseTypesRules.ParseGetOp("refuse", Row7), "unknown get op");
        });

        runner.Add("the terminal table maps each path terminal to one C# width", () =>
        {
            Check.Equal("u8", GenBaseTypesRules.CsTerminals["bool"]);
            Check.Equal("u16", GenBaseTypesRules.CsTerminals["ushort"]);
            Check.Equal("i64", GenBaseTypesRules.CsTerminals["long"]);
            Check.Equal("f32", GenBaseTypesRules.CsTerminals["float"]);
        });

        runner.Add("typeForNative: a cs_type may widen the path terminal, never narrow or flip it", () =>
        {
            var context = new GenerationContext { Label = "test.csv row 7" };
            ParsedPath age = GenBaseTypesRules.ParsePath("@0x1ca:u16", Row7);
            Check.Equal("kBaseTypeU16", GenBaseTypesRules.TypeForNative(age, "int", context));
            Check.Equal("kBaseTypeU16", GenBaseTypesRules.TypeForNative(age, "ushort", context));
            Check.ThrowsMatch(() => GenBaseTypesRules.TypeForNative(age, "byte", context), "disagrees with cs_type 'byte'");
            Check.ThrowsMatch(() => GenBaseTypesRules.TypeForNative(age, "sbyte", context), "disagrees with cs_type 'sbyte'");
            Check.ThrowsMatch(() => GenBaseTypesRules.TypeForNative(GenBaseTypesRules.ParsePath("@0x10:i32", Row7), "ushort", context), "disagrees with cs_type 'ushort'");
            Check.ThrowsMatch(() => GenBaseTypesRules.TypeForNative(GenBaseTypesRules.ParsePath("@0x10:u32", Row7), "int", context), "disagrees with cs_type 'int'");
        });

        runner.Add("the refusal codes are the closed set", () =>
        {
            Check.Equal("derived,identity,no-mutator,write-none", string.Join(",", GenBaseTypesRules.SetReasons.OrderBy(value => value, StringComparer.Ordinal)));
        });

        runner.Add("shared address: two runtime members with one path and no declaration fail naming both", () =>
        {
            string members = SharedHeader + "\n" +
                             SharedRow("Age", "age", "1", "int", "@0x14:i32", "") +
                             SharedRow("AgeCopy", "age_copy", "2", "int", "@0x14:i32", "");
            using Fixture fixture = MakeFixture(members: members);
            Check.ThrowsMatch(() => BuildTemp(fixture),
                @"Character\.Age \(members\.csv row \d+\) and Character\.AgeCopy \(members\.csv row \d+\) share the address @0x14:i32");
        });

        runner.Add("shared address: a synonym pair and a mask pair are declared and build", () =>
        {
            string synonym = SharedHeader + "\n" +
                             SharedRow("Age", "age", "1", "int", "@0x14:i32", "canonical") +
                             SharedRow("AgeCopy", "age_copy", "2", "int", "@0x14:i32", "synonym:Age");
            using (Fixture fixture = MakeFixture(members: synonym))
            {
                Check.Equal(2, BuildTemp(fixture).Counts.Native);
            }

            string mask = SharedHeader + "\n" +
                          SharedRow("FlagA", "flag_a", "1", "bool", "@0x14:u8&1", "mask") +
                          SharedRow("FlagB", "flag_b", "2", "bool", "@0x14:u8&2", "mask");
            using (Fixture fixture = MakeFixture(members: mask))
            {
                Check.Equal(2, BuildTemp(fixture).Counts.Native);
            }
        });

        runner.Add("shared address: mask without a mask step and a synonym to another address fail", () =>
        {
            string noMask = SharedHeader + "\n" +
                            SharedRow("FlagA", "flag_a", "1", "bool", "@0x14:u8&1", "mask") +
                            SharedRow("FlagB", "flag_b", "2", "bool", "@0x14:u8", "mask");
            using (Fixture fixture = MakeFixture(members: noMask))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "alias=mask but the path has no mask");
            }

            string stray = SharedHeader + "\n" +
                           SharedRow("Age", "age", "1", "int", "@0x14:i32", "canonical") +
                           SharedRow("AgeCopy", "age_copy", "2", "int", "@0x14:i32", "synonym:Nope");
            using (Fixture fixture = MakeFixture(members: stray))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "synonym 'Nope' is not a member at the same address");
            }
        });

        runner.Add("temp manifest: check passes after write, fails after a one-character edit", () =>
        {
            using Fixture fixture = MakeFixture();
            BaseTypesResult first = BuildTemp(fixture);
            Check.Equal(3, first.Bases.Count);
            Check.Equal(1, first.Counts.Native);
            GenBaseTypes.ScaffoldMissing(first, new BaseTypesScaffoldOptions { OutDir = fixture.Api });
            GenBaseTypes.WriteOutputs(first, new BaseTypesWriteOptions { ApiDir = fixture.Api, NativeDir = fixture.Native });
            Check.Equal(0, GenBaseTypes.CheckOutputs(first, new BaseTypesCheckOptions { ApiDir = fixture.Api }).Count);
            string edited = Members.Replace("Character,Age,", "Character,Agee,", StringComparison.Ordinal);
            Temp.Write(fixture.Paths.Members, edited);
            BaseTypesResult second = BuildTemp(fixture);
            List<string> failures = GenBaseTypes.CheckOutputs(second, new BaseTypesCheckOptions { ApiDir = fixture.Api });
            Check.True(failures.Count > 0, "a one-character edit must fail --check");
            Check.True(failures.Any(line => line.Contains("does not match the manifest", StringComparison.Ordinal)), string.Join("\n", failures));
        });

        runner.Add("temp manifest: writeOutputs refuses an output outside the declared roots", () =>
        {
            using Fixture fixture = MakeFixture();
            string escape = Path.Combine(fixture.Root, "Provenance.g.cs");
            BaseTypesResult result = BuildTemp(fixture, escape);
            Check.ThrowsMatch(() => GenBaseTypes.WriteOutputs(result, new BaseTypesWriteOptions { ApiDir = fixture.Api, NativeDir = fixture.Native }),
                @"is outside .*pass every output path for this run");
            Check.Equal(false, File.Exists(escape), "the refused write must not land");
            Check.Equal(0, Directory.GetFileSystemEntries(fixture.Api).Length, "no output is written before the refusal");
        });

        runner.Add("temp manifest: scaffold creates missing hand files once and never overwrites", () =>
        {
            using Fixture fixture = MakeFixture();
            BaseTypesResult result = BuildTemp(fixture);
            List<string> created = GenBaseTypes.ScaffoldMissing(result, new BaseTypesScaffoldOptions { OutDir = fixture.Api });
            Check.Equal("Building.cs,Character.cs,Title.cs",
                string.Join(",", created.Select(path => Path.GetFileName(path)).OrderBy(name => name, StringComparer.Ordinal)));
            Check.True(created.All(File.Exists));
            Check.Equal(0, GenBaseTypes.ScaffoldMissing(result, new BaseTypesScaffoldOptions { OutDir = fixture.Api }).Count);
            string hand = Path.Combine(fixture.Api, "Building.cs");
            Temp.Write(hand, Temp.Read(hand) + "\n// keep-me\n");
            GenBaseTypes.ScaffoldMissing(result, new BaseTypesScaffoldOptions { OutDir = fixture.Api });
            Check.Match(Temp.Read(hand), "keep-me");
        });

        runner.Add("temp manifest: a hand member emits no body in the generated partial", () =>
        {
            using Fixture fixture = MakeFixture();
            BaseTypesResult result = BuildTemp(fixture);
            string title = OutputText(result, "Title.g.cs");
            Check.Match(title, "kExpectedHandMembers = 1");
            Check.Match(title, @"1 hand member lives in Title\.cs");
            Check.DoesNotMatch(title, @"^\s*public\s+[^/]*\bLiege\b", "hand member emitted", RegexOptions.Multiline);
            Check.DoesNotMatch(title, @"public\s+object");
            string character = OutputText(result, "Character.g.cs");
            Check.Match(character, "public unsafe int Age");
            Check.DoesNotMatch(character, @"public\s+object");
        });

        runner.Add("temp manifest: content and hand members never appear in the native table", () =>
        {
            using Fixture fixture = MakeFixture();
            BaseTypesResult result = BuildTemp(fixture);
            string header = OutputText(result, "ck2net_base_table.g.h");
            Check.Match(header, @"""Character\.Age""");
            Check.DoesNotMatch(header, @"""Title\.Liege""");
            Check.DoesNotMatch(header, @"""Building\.Holding""");
            Check.Match(header, "kBaseMemberCount = 1;");
            Check.Match(header, "kBaseManifestMemberCount = 3;");
        });

        runner.Add("temp manifest: a unit row that is not the unit's int store is refused naming the row", () =>
        {
            using (Fixture fixture = MakeFixture(members: Members + ContentMemberRow("GoldCost", "gold_cost", "float", "@0x46c:f32"),
                       fields: FieldsHeader + "building,gold_cost,milli\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 5: unit 'milli' needs store type 'int', and the row types it 'float'");
            }

            using (Fixture fixture = MakeFixture(members: Members + ContentMemberRow("GoldCost", "gold_cost", "int", "@0x46c:i64"),
                       fields: FieldsHeader + "building,gold_cost,milli\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 5: unit 'milli' needs a 4-byte int store, and the row's path is '@0x46c:i64'");
            }

            using (Fixture fixture = MakeFixture(members: Members + ContentMemberRow("BuildTime", "build_time", "long", "@0x478:i32"),
                       fields: FieldsHeader + "building,build_time,days\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 5: unit 'days' needs store type 'int', and the row types it 'long'");
            }

            using (Fixture fixture = MakeFixture(members: Members + ContentMemberRow("BuildTime", "build_time", "int", "@0x478:i64"),
                       fields: FieldsHeader + "building,build_time,days\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 5: unit 'days' needs a 4-byte int store, and the row's path is '@0x478:i64'");
            }
        });

        runner.Add("temp manifest: a unit on a compound or container row is refused naming the row", () =>
        {
            using (Fixture fixture = MakeFixture(members: Members, fields: FieldsHeader + "building,holding_type,milli\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 4: unit 'milli' needs store type 'int', and the row types it 'HoldingCategory'");
            }

            using (Fixture fixture = MakeFixture(members: Members + ContentMemberRow("Prerequisites", "prerequisites", "IList<string>", ""),
                       fields: FieldsHeader + "building,prerequisites,days\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 5: unit 'days' needs store type 'int', and the row types it 'IList<string>'");
            }

            using (Fixture fixture = MakeFixture(members: Members + ContentMemberRow("Weird", "weird", "string", ""),
                       fields: FieldsHeader + "building,weird,milli\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 5: unit 'milli' needs store type 'int', and the row types it 'string'");
            }
        });

        runner.Add("temp manifest: each days row's doc cites its own locator, not build_time's", () =>
        {
            string buildTimeLocator = "0x140189DF0#L69";
            string cooldownLocator = "0x140111111#L12";
            string members = Members +
                             ContentMemberRow("BuildTime", "build_time", "int", "@0x478:i32", buildTimeLocator) +
                             ContentMemberRow("Cooldown", "cooldown", "int", "@0x47c:i32", cooldownLocator);
            string fields = FieldsHeader + "building,build_time,days\nbuilding,cooldown,days\n";
            using Fixture fixture = MakeFixture(members: members, fields: fields);
            string building = BuildingText(BuildTemp(fixture));
            string buildTimeLine = building.Split('\n').First(line => line.Contains("public int BuildTime", StringComparison.Ordinal));
            string cooldownLine = building.Split('\n').First(line => line.Contains("public int Cooldown", StringComparison.Ordinal));
            Check.Match(buildTimeLine, "plain days in both directions: not the x1000 members; proved by ");
            Check.True(buildTimeLine.Contains(buildTimeLocator, StringComparison.Ordinal), buildTimeLine);
            Check.True(!buildTimeLine.Contains(cooldownLocator, StringComparison.Ordinal), buildTimeLine);
            Check.Match(cooldownLine, "plain days in both directions: not the x1000 members; proved by ");
            Check.True(cooldownLine.Contains(cooldownLocator, StringComparison.Ordinal), cooldownLine);
            Check.True(!cooldownLine.Contains(buildTimeLocator, StringComparison.Ordinal), cooldownLine);
        });

        runner.Add("temp manifest: a days row with no locator is refused", () =>
        {
            using Fixture fixture = MakeFixture(
                members: Members + ContentMemberRow("BuildTime", "build_time", "int", "@0x478:i32", ""),
                fields: FieldsHeader + "building,build_time,days\n");
            Check.ThrowsMatch(() => BuildTemp(fixture), @"members\.csv row 5: 'locator' is empty");
        });

        runner.Add("temp manifest: GetBag is a strict read and generated code has no type coercion", () =>
        {
            using Fixture fixture = MakeFixture();
            string building = BuildingText(BuildTemp(fixture));
            Check.DoesNotMatch(building, @"Convert\.ChangeType");
            Check.DoesNotMatch(building, @"using System\.Globalization;");
            Check.Match(building, @"throw new InvalidCastException\(""ck2net: "" \+ field \+ "" recorded """);
            Check.Match(building, @"GetBag<HoldingCategory>\(""holding_type""");
        });

        runner.Add("temp manifest: a list member reads through the mutable List helper", () =>
        {
            using Fixture fixture = MakeFixture(
                members: Members +
                         ContentMemberRow("Prerequisites", "prerequisites", "IList<string>", "") +
                         ContentMemberRow("BuildsWithPrestige", "builds_with_prestige", "IList<int>", ""));
            string building = BuildingText(BuildTemp(fixture));
            Check.Match(building, @"get => List\(""prerequisites""\);");
            Check.Match(building, @"set => Set\(""prerequisites"", System\.Linq\.Enumerable\.ToArray\(value\)\);");
            Check.Match(building, @"get => ListOf<int>\(""builds_with_prestige""\);");
            Check.DoesNotMatch(building, @"Array\.Empty<", "a list getter never falls back to a fixed-size array");
        });

        runner.Add("temp manifest: a mixed Base fails with the instance-split instruction", () =>
        {
            using Fixture fixture = MakeFixture(
                members: Members + "character,Character,Bonus,bonus,0,content,int,,@0x18:i32,bag,refuse,get+set,inferred,1,0,loc,,derived,note,\n");
            Check.ThrowsMatch(() => BuildTemp(fixture), @"split the kind: content keeps Character .*CharacterInstance");
        });

        runner.Add("temp manifest: shape is authoritative for a content row on a handle-struct Base", () =>
        {
            using Fixture fixture = MakeFixture(
                members: Members + "title,Title,Name,name,0,content,string,,,bag,bag,get+set,proved,2,0,loc,,,note,\n");
            Check.ThrowsMatch(() => BuildTemp(fixture), "content member requires definition-class");
        });

        runner.Add("temp manifest: shape is authoritative for a runtime row on a definition-class Base", () =>
        {
            using Fixture fixture = MakeFixture(
                members: Members + "building,Building,Level,level,1,runtime,int,,@0x18:i32,raw,refuse,get+set,proved,1,0,loc,,write-none,note,\n");
            Check.ThrowsMatch(() => BuildTemp(fixture), "runtime member requires handle-struct");
        });

        runner.Add("temp manifest: an empty cs_type on a non-hand member fails by row", () =>
        {
            using (Fixture fixture = MakeFixture(
                       members: Members + "building,Building,Bad,bad,0,content,,,,bag,refuse,get+set,proved,3,0,loc,,derived,note,\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"row 5: 'cs_type' is empty");
            }

            using (Fixture fixture = MakeFixture(
                       members: Members + "character,Character,Bad,bad,1,runtime,,,@0x14:i32,raw,refuse,get+set,proved,1,0,loc,,write-none,note,\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"row 5: 'cs_type' is empty");
            }
        });

        const string CharacterIdRow = "character,Character,handle-struct,CCharacter,,,,0x1ec,0x14,scope-link,loc,proved,note,Id,int,loc,,,,";
        const string CharacterNoIdRow = "character,Character,handle-struct,CCharacter,,,,0x1ec,0x14,scope-link,loc,proved,note,,,,,,,fixture: the seeded id row is not in this fixture";
        string WithIdBases() => Bases.Replace(CharacterNoIdRow, CharacterIdRow, StringComparison.Ordinal);
        string IdMemberRow() => WithId.Substring(WithId.IndexOf('\n') + 1);

        runner.Add("temp manifest: identity Id needs its seeded members.csv row", () =>
        {
            using (Fixture fixture = MakeFixture(bases: WithIdBases()))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "identity Id needs an Id member in members.csv");
            }

            using (Fixture fixture = MakeFixture(bases: WithIdBases(), members: Members + IdMemberRow()))
            {
                BaseTypesResult result = BuildTemp(fixture);
                string character = OutputText(result, "Character.g.cs");
                Check.Match(character, "public unsafe int Id");
                Check.Match(character, "TrySetId");
                Check.DoesNotMatch(character, "_name");
            }
        });

        runner.Add("temp manifest: a definition Base emits Name, Title and Description as keys", () =>
        {
            using Fixture fixture = MakeFixture();
            BaseTypesResult result = BuildTemp(fixture);
            string building = OutputText(result, "Building.g.cs");
            Check.Match(building, @"public Building\(string name\)");
            Check.Match(building, @"ArgumentNullException\.ThrowIfNull\(name\)");
            Check.Match(building, @"public string Name => _name;");
            Check.Match(building, @"public string Title => _name; // localisation key, not text");
            Check.Match(building, @"public string Description => _name \+ ""_desc""; // localisation key, not text");
            string title = OutputText(result, "Title.g.cs");
            Check.DoesNotMatch(title, "_name", "a Base with no identity surface declares no name field");
        });

        runner.Add("temp manifest: a Name identity with no loc key still emits Name", () =>
        {
            using Fixture fixture = MakeFixture(
                bases: Bases.Replace(",{name},{name}_desc,game:localisation/v1_10.csv#L1302,", ",,,,", StringComparison.Ordinal));
            BaseTypesResult result = BuildTemp(fixture);
            string building = OutputText(result, "Building.g.cs");
            Check.Match(building, @"public Building\(string name\)");
            Check.Match(building, @"public string Name => _name;");
            Check.DoesNotMatch(building, @"public string Title");
            Check.DoesNotMatch(building, @"public string Description");
        });

        runner.Add("temp manifest: a loc template must hold a placeholder, and a key needs its evidence", () =>
        {
            using (Fixture fixture = MakeFixture(bases: Bases.Replace("{name},{name}_desc", "Title,Desc", StringComparison.Ordinal)))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"loc_title: 'Title' has no placeholder");
            }

            using (Fixture fixture = MakeFixture(bases: Bases.Replace("game:localisation/v1_10.csv#L1302", "", StringComparison.Ordinal)))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "a loc key needs a loc_evidence citation");
            }

            using (Fixture fixture = MakeFixture(bases: Bases.Replace("{name}_desc", "{name}_{other}", StringComparison.Ordinal)))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "unbalanced or unknown placeholder");
            }

            using (Fixture fixture = MakeFixture(bases: Bases.Replace("{name}_desc", "{field:Name}_desc", StringComparison.Ordinal)))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "unbalanced or unknown placeholder");
            }
        });

        runner.Add("temp manifest: {field:name} reads the recorded field and brings GetBag with it", () =>
        {
            string bases = Bases.Replace("{name},{name}_desc", "{field:name},{name}_desc", StringComparison.Ordinal);
            string members = string.Join("\n", Members.Split('\n').Where(line => !line.StartsWith("building,", StringComparison.Ordinal)));
            using Fixture fixture = MakeFixture(bases: bases, members: members);
            BaseTypesResult result = BuildTemp(fixture);
            string building = OutputText(result, "Building.g.cs");
            Check.Match(building, @"public string Title => GetBag<string>\(""name"", """"\);", "a field key reads the bag");
            Check.Match(building, @"private T GetBag<T>\(", "GetBag is emitted even with no bag member");
            Check.Match(building, @"public string Description => _name \+ ""_desc"";");
        });

        runner.Add("temp manifest: a row that answers neither says why in surface_note", () =>
        {
            using Fixture fixture = MakeFixture(
                bases: Bases.Replace("no runtime id offset is recorded", "", StringComparison.Ordinal));
            Check.ThrowsMatch(() => BuildTemp(fixture), "every Base answers with an identity or a loc key, or a surface_note");
        });

        runner.Add("temp manifest: a content member cannot take the surface's name", () =>
        {
            using Fixture fixture = MakeFixture(
                members: Members + "building,Building,Title,title,0,content,string,,,bag,bag,get+set,proved,3,0,loc,,,note,\n");
            Check.ThrowsMatch(() => BuildTemp(fixture), "collides with the identity surface of Building");
        });

        runner.Add("temp manifest: a script key may be called Title when the row derives no such key", () =>
        {
            string bases = Bases.Replace(
                "building,Building,definition-class,,buildings,both,fixture:save,0x7a8,0x460,loader,loc,proved,note,Name,string,game:common/buildings/00_buildings.txt#L19,{name},{name}_desc,game:localisation/v1_10.csv#L1302,",
                "building,Building,definition-class,,buildings,both,fixture:save,0x7a8,0x460,loader,loc,proved,note,Name,string,game:common/buildings/00_buildings.txt#L19,,,,",
                StringComparison.Ordinal);
            string members = Members + "building,Building,Title,title,0,content,string,,,bag,bag,get+set,proved,3,0,loc,,,note," + "\n";
            using Fixture fixture = MakeFixture(bases: bases, members: members);
            string building = BuildingText(BuildTemp(fixture));
            Check.Match(building, "public string Title");
            Check.Match(building, @"GetBag<string>\(""title"",");
            Check.DoesNotMatch(building, @"public string Title => _name;", "the row derives no title key, so the surface emits none");
            Check.Match(building, @"public string Name => _name;", "the identity member is still emitted");
        });

        runner.Add("temp manifest: an accepting kind carries one ModifierBlock, a kind that rejects the vocabulary carries none", () =>
        {
            using Fixture fixture = MakeFixture(modifiers: ModifierTableCsv("building", "Building", null));
            BaseTypesResult result = BuildTemp(fixture);
            Check.Equal(1, result.Counts.ModifierEntities);
            Check.Equal(191, result.Counts.ModifierProperties);
            Check.Equal(192, result.Counts.ModifierRows);
            string building = OutputText(result, "Building.g.cs");
            Check.Match(building, "public ModifierBlock Modifiers");
            Check.Match(building, @"new ModifierBlock\(Values, Set\)");
            string block = OutputText(result, "ModifierBlock.g.cs");
            Check.Match(block, @"public const int SlotCount = 191;");
            Check.Match(block, @"public float Key0\b");
            Check.Match(block, @"get => Get\(""key_0""\);");
            Check.Match(block, @"set => Set\(""key_0"", value\);");
            Check.Match(block, "\"key_7\",");
            Check.Match(block, @"case ""key_7"": return 7;");
            Check.DoesNotMatch(block, "HorseArchers", "a script-defined name has no property: its token is interned at load");
            string delegates = OutputText(result, "DynamicModifierBlock.g.cs");
            Check.Match(delegates, @"public const int SlotCount = 191;");
            Check.Match(delegates, @"public Func<Character, float>\? Key0\b");
            Check.Match(delegates, @"get => _slots\[0\];");
            Check.Match(delegates, @"set => _slots\[0\] = value;");
            Check.Match(delegates, "\"key_7\",");
            Check.DoesNotMatch(delegates, "HorseArchers", "the delegate block follows the same slot table");
            string title = OutputText(result, "Title.g.cs");
            Check.DoesNotMatch(title, "Modifiers", "a kind without the vocabulary carries no block");
            string slots = OutputText(result, "ck2net_modifier_table.g.h");
            Check.Match(slots, "\"key_0\", 0x0u,\n         \"0x140866BB0#L61 \\(FUN_1408667e0: token 0x2710, slot 0x0 = 0\\)\"");
            Check.Match(slots, "\"key_1\", 0x1u,");
            Check.DoesNotMatch(slots, "horse_archers", "a script-defined name has no slot row");
            GenBaseTypes.ScaffoldMissing(result, new BaseTypesScaffoldOptions { OutDir = fixture.Api });
            Temp.Write(Path.Combine(fixture.Api, "ModifierBlock.cs"), "// the hand part\n");
            GenBaseTypes.WriteOutputs(result, new BaseTypesWriteOptions { ApiDir = fixture.Api, NativeDir = fixture.Native });
            Check.Equal(0, GenBaseTypes.CheckOutputs(result, new BaseTypesCheckOptions { ApiDir = fixture.Api }).Count);
        });

        runner.Add("temp manifest: a changed slot makes the modifier table drift fail", () =>
        {
            using Fixture fixture = MakeFixture(modifiers: ModifierTableCsv("building", "Building", null));
            BaseTypesResult result = BuildTemp(fixture);
            GenBaseTypes.ScaffoldMissing(result, new BaseTypesScaffoldOptions { OutDir = fixture.Api });
            Temp.Write(Path.Combine(fixture.Api, "ModifierBlock.cs"), "// the hand part\n");
            GenBaseTypes.WriteOutputs(result, new BaseTypesWriteOptions { ApiDir = fixture.Api, NativeDir = fixture.Native });
            string changed = ModifierTableCsv("building", "Building", null)
                .Replace("key_7,Key7,7,10007,int,property,", "key_7,Key7,8,10007,int,property,", StringComparison.Ordinal)
                .Replace("key_8,Key8,8,10008,int,property,", "key_8,Key8,7,10008,int,property,", StringComparison.Ordinal);
            using Fixture movedFixture = MakeFixture(modifiers: changed);
            BaseTypesResult moved = BuildTemp(movedFixture);
            Check.True(OutputText(moved, "ck2net_modifier_table.g.h") != OutputText(result, "ck2net_modifier_table.g.h"),
                "the generated slot table follows the CSV");
            List<string> failures = GenBaseTypes.CheckOutputs(moved, new BaseTypesCheckOptions { ApiDir = fixture.Api });
            Check.True(failures.Any(line => line.Contains("ck2net_modifier_table.g.h", StringComparison.Ordinal)),
                "the committed table disagrees with the moved slot");
        });

        runner.Add("temp manifest: an accepting kind that loses a modifier key fails the gate", () =>
        {
            string bases = Bases + "trait,Trait,definition-class,,traits,,,0,,loader,loc,proved,note,Name,string,game:common/traits/00_traits.txt#L19,{name},{name}_desc,game:localisation/text1.csv#L18660," + "\n";
            string members = Members + "trait,Trait,Intrigue,intrigue,0,content,int,,,bag,bag,get+set,proved,3,0,loc,,,note," + "\n";
            string trait = string.Join("\n", ModifierTableCsv("trait", "Trait", null).Split('\n').Skip(1)
                .Where(line => !line.StartsWith("trait,Trait,key_7,", StringComparison.Ordinal)));
            using Fixture fixture = MakeFixture(bases: bases, members: members, modifiers: ModifierTableCsv("building", "Building", null) + trait);
            Check.ThrowsMatch(() => BuildTemp(fixture), "Trait covers 191 keys, not the 192 every other accepting kind covers; missing key_7");
        });

        runner.Add("temp manifest: a modifier row on a handle Base fails with the split instruction", () =>
        {
            using Fixture fixture = MakeFixture(modifiers: ModifierTableCsv("character", "Character", null));
            Check.ThrowsMatch(() => BuildTemp(fixture), "a modifier block needs definition-class");
        });

        runner.Add("wireScript: a script cell that names two spellings records the first one", () =>
        {
            Check.Equal("only_men", GenBaseTypesRender.WireScript("only_men|only_women"));
            Check.Equal("only_capable", GenBaseTypesRender.WireScript("only_capable|capable_only"));
            Check.Equal("is_triggered_only", GenBaseTypesRender.WireScript("is_triggered_only"));
        });

        runner.Add("censusCoverage: a row on the family's Base, the option's Base and a shared spelling all cover", () =>
        {
            CensusCoverageResult report = GenBaseTypesModel.CensusCoverage(Census, new[]
            {
                new CensusRow("event", "title"),
                new CensusRow("event", "only_capable|capable_only"),
                new CensusRow("event_option", "name"),
                new CensusRow("event_option", "<any effect key>"),
                new CensusRow("decision", "ai"),
                new CensusRow("decision", "<any other key>"),
                new CensusRow("event", "desc.text|desc.trigger"),
            });
            Check.Equal(9, report.Keys, "the two block-kinds and the directive are not keys");
            Check.Equal(0, report.Uncovered.Count);
        });

        runner.Add("censusCoverage: a key with no row is uncovered, and a block-kind is never asked for", () =>
        {
            CensusCoverageResult report = GenBaseTypesModel.CensusCoverage(Census, new[]
            {
                new CensusRow("event", "title"),
                new CensusRow("event_option", "name"),
                new CensusRow("decision", "ai"),
            });
            Check.Equal(
                "decisions/<any other key>,events/capable_only,events/desc.text,events/desc.trigger,events/only_capable,events/option.<any effect key>",
                string.Join(",", report.Uncovered.OrderBy(key => key, StringComparer.Ordinal)));
            Check.True(!report.Uncovered.Any(key => key.Contains("character_event", StringComparison.Ordinal)), "a block-kind is not a key");
        });

        runner.Add("temp manifest: an ordinal or both save form carries Order, a name or none form does not", () =>
        {
            foreach (string save in new[] { "ordinal", "both" })
            {
                using Fixture fixture = MakeFixture(bases: WithBuildingSave(save), kinds: KindsFor(save));
                string building = BuildingText(BuildTemp(fixture));
                Check.Match(building, @"public int Order \{ set => Set\(""\$order"", value\); \}");
                Check.DoesNotMatch(building, "Save form: ", "the save form is a CSV column, not a comment");
            }

            foreach (string save in new[] { "name", "none" })
            {
                using Fixture fixture = MakeFixture(bases: WithBuildingSave(save), kinds: KindsFor(save));
                string building = BuildingText(BuildTemp(fixture));
                Check.DoesNotMatch(building, "public int Order", "only an ordinal save form gets the member");
                Check.DoesNotMatch(building, @"\$order", "a kind with no ordinal save has no $order writer");
            }
        });

        runner.Add("temp manifest: a content kind with no recorded save form gets no Order", () =>
        {
            string bases = Bases + "artifact,Artifact,definition-class,,artifacts,,,0x10,0x0,loader,loc,proved,note," +
                           "Name,string,game:common/artifacts/00_artifacts.txt#L1,,,,\n";
            using Fixture fixture = MakeFixture(bases: bases);
            BaseTypesResult result = BuildTemp(fixture);
            Check.Match(BuildingText(result), "public int Order");
            string artifact = OutputText(result, "Artifact.g.cs");
            Check.DoesNotMatch(artifact, "public int Order", "no recorded form means no member, not a guess");
        });

        runner.Add("temp manifest: a save form is a closed set, needs its evidence, and needs a content kind", () =>
        {
            using (Fixture fixture = MakeFixture(bases: WithBuildingSave("weekly"), kinds: KindsFor("weekly")))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "save 'weekly' is not none, name, ordinal or both");
            }

            using (Fixture fixture = MakeFixture(bases: Bases.Replace("both,fixture:save,", "both,,", StringComparison.Ordinal), kinds: KindsFor("both")))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "save both has no save_evidence citation");
            }

            using (Fixture fixture = MakeFixture(bases: Bases.Replace("buildings,both,fixture:save,", ",both,fixture:save,", StringComparison.Ordinal), kinds: KindsFor("both")))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "a save form needs a content_kind");
            }

            using (Fixture fixture = MakeFixture(
                       bases: Bases.Replace("character,Character,handle-struct,CCharacter,,,,", "character,Character,handle-struct,CCharacter,,name,fixture:save,", StringComparison.Ordinal),
                       kinds: KindsFor("both")))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "a save form needs definition-class");
            }
        });

        runner.Add("temp manifest: identity Ordinal must carry an ordinal save form", () =>
        {
            string TraitRow(string save) => "trait,Trait,definition-class,,traits," +
                                            (save == "" ? ",," : save + ",fixture:save,") +
                                            "0xfb0,0x0,loader,loc,proved,note,Ordinal,int,fixture:identity,{name},{name}_desc,fixture:loc,\n";
            foreach (string save in new[] { "", "name", "none" })
            {
                using Fixture fixture = MakeFixture(bases: Bases + TraitRow(save));
                Check.ThrowsMatch(() => BuildTemp(fixture), "identity Ordinal means the save stores an index, so save must be ordinal or both");
            }

            using (Fixture fixture = MakeFixture(bases: Bases + TraitRow("ordinal")))
            {
                string trait = OutputText(BuildTemp(fixture), "Trait.g.cs");
                Check.Match(trait, "public int Order");
            }
        });

        runner.Add("temp manifest: the pilot kinds.csv save form must agree with bases.csv", () =>
        {
            using Fixture fixture = MakeFixture(kinds: KindsFor("name"));
            Check.ThrowsMatch(() => BuildTemp(fixture), @"kinds\.csv save 'name' disagrees with the bases\.csv save 'both'");
        });

        runner.Add("temp manifest: the pilot kinds.csv checks base assignment, closed set and duplicates", () =>
        {
            using (Fixture fixture = MakeFixture(kinds: "kind,family,save\n" + "building,buildings,weekly\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "unknown save form 'weekly'");
            }

            using (Fixture fixture = MakeFixture(kinds: "kind,family,save,base\n" + "building,buildings,both,bogus_base\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), @"base 'bogus_base' has no row in ck2net/gen/base/bases\.csv");
            }

            using (Fixture fixture = MakeFixture(
                       kinds: "kind,family,save,base\nbuilding,buildings,both,building\nbuilding2,buildings,name,building\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "base 'building' appears twice");
            }

            using (Fixture fixture = MakeFixture(kinds: "kind,family,save\nbuilding,not_a_census_kind,both\n"))
            {
                Check.Match(BuildingText(BuildTemp(fixture)), "public int Order");
            }
        });

        runner.Add("temp manifest: two bases may share a census content_kind and each kind maps to its own base", () =>
        {
            string header21 = "surface_note,census_fields\n";
            string bases21 = Bases.Replace("surface_note\n", header21, StringComparison.Ordinal);
            bases21 = string.Join("\n", bases21.Split('\n').Select(line =>
                line == "" || line.StartsWith("entity,", StringComparison.Ordinal) ? line : line + ","));
            if (!bases21.EndsWith("\n", StringComparison.Ordinal))
            {
                bases21 += "\n";
            }

            string groupRow = "culture_group,CultureGroup,definition-class,,cultures,name,fixture:save,0x168,0x0,loader,loc,proved,note," +
                              "Name,string,fixture:loc,{name},,fixture:loc,,yes\n";
            string leafRow = "culture,Culture,definition-class,,cultures,name,fixture:save,0x830,0x0,loader,loc,proved,note," +
                             "Name,string,fixture:loc,{name},,fixture:loc,,\n";
            string kinds = "kind,family,save,base\nbuilding,buildings,both,building\n" +
                           "culture_group,cultures,name,culture_group\nculture,cultures,name,culture\n";
            using (Fixture fixture = MakeFixture(bases: bases21 + groupRow + leafRow, kinds: kinds))
            {
                BaseTypesResult result = BuildTemp(fixture);
                Check.Match(OutputText(result, "CultureGroup.g.cs"), "public sealed partial class CultureGroup");
                Check.Match(OutputText(result, "Culture.g.cs"), "public sealed partial class Culture");
            }

            string unmarkedGroup = groupRow.Replace(",,yes\n", ",,\n", StringComparison.Ordinal);
            using (Fixture fixture = MakeFixture(bases: bases21 + unmarkedGroup + leafRow, kinds: kinds))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture),
                    @"content_kind 'cultures' is shared by culture_group, culture; mark the census-described base with census_fields=yes");
            }

            string bothMarked = leafRow.Replace(",,\n", ",,yes\n", StringComparison.Ordinal);
            using (Fixture fixture = MakeFixture(bases: bases21 + groupRow + bothMarked, kinds: kinds))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture),
                    @"content_kind 'cultures' has more than one census_fields=yes row \(culture_group, culture\)");
            }
        });

        runner.Add("temp manifest: a member row cannot take the generated Order name", () =>
        {
            using Fixture fixture = MakeFixture(
                members: Members + "building,Building,Order,order,0,content,int,0,@0x4:i32,bag,bag,get+set,proved,3,0,loc,,,note,\n");
            Check.ThrowsMatch(() => BuildTemp(fixture), "'Order' is generated from the 'both' save form of building");
        });

        runner.Add("set=do: a numeric placeholder emits value - current and a native effect row", () =>
        {
            using Fixture fixture = MakeFixture(
                members: PlaceholderMember("sbyte", "@0x1e2:i8"),
                dispatch: DispatchHeader + "change_thing,7,effect_switch,0x14054529a\n",
                nativeKeys: NativeKeysHeader + "character,change_thing,7,numeric,int-or-name\n");
            BaseTypesResult result = BuildTemp(fixture);
            Check.Equal(1, result.Counts.Effect);
            string character = OutputText(result, "Character.g.cs");
            Check.Match(character, @"public unsafe sbyte ChangeThing // setter is an effect: refuses outside a body");
            Check.Match(character, "sbyte current = ChangeThing;");
            Check.Match(character, @"if \(current == sbyte\.MinValue\)");
            Check.Match(character, @"\(long\)\(value\) - \(long\)\(current\)");
            Check.Match(character, "kChangeThing, 0,");
            string table = OutputText(result, "ck2net_base_table.g.h");
            Check.Match(table, "kBaseOpEffect");
            Check.Match(table, @"""change_thing"", kBaseEffectDelta");
        });

        runner.Add("set=do: a bool placeholder carries yes/no, not a delta", () =>
        {
            using Fixture fixture = MakeFixture(
                members: PlaceholderMember("bool", "@0x1dc:u8"),
                dispatch: DispatchHeader + "change_thing,7,both,0x14054529a\n",
                nativeKeys: NativeKeysHeader + "character,change_thing,7,yes-no,int\n");
            BaseTypesResult result = BuildTemp(fixture);
            string character = OutputText(result, "Character.g.cs");
            Check.Match(character, @"public unsafe bool ChangeThing // setter is an effect: refuses outside a body");
            Check.Match(character, @"value \? 1L : 0L");
            Check.DoesNotMatch(character, "current = ChangeThing");
            string table = OutputText(result, "ck2net_base_table.g.h");
            Check.Match(table, @"""change_thing"", kBaseEffectBool");
        });

        runner.Add("set=do: no effect arm and a mismatched form are refused with the token named", () =>
        {
            using (Fixture fixture = MakeFixture(
                       members: PlaceholderMember("int", "@0x1e2:i32"),
                       dispatch: DispatchHeader + "other_key,8,effect_switch,0x14054529a\n",
                       nativeKeys: NativeKeysHeader + "character,change_thing,7,numeric,int-or-name\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "set=do but token 7 has no effect arm");
            }

            using (Fixture fixture = MakeFixture(
                       members: PlaceholderMember("int", "@0x1e2:i32"),
                       dispatch: DispatchHeader + "change_thing,7,effect_switch,0x14054529a\n",
                       nativeKeys: NativeKeysHeader + "character,change_thing,7,yes-no,int\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "a numeric placeholder needs a numeric key");
            }

            using (Fixture fixture = MakeFixture(
                       members: PlaceholderMember("int", "@0x1e2:i32"),
                       dispatch: DispatchHeader + "change_thing,7,effect_switch,0x14054529a\n",
                       nativeKeys: NativeKeysHeader + "character,other_key,8,numeric,int-or-name\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "set=do but token 7 has no native-key row");
            }

            using (Fixture fixture = MakeFixture(
                       members: PlaceholderMember("int", "@0x1e2:i32"),
                       dispatch: DispatchHeader + "other_key,7,effect_switch,0x14054529a\n",
                       nativeKeys: NativeKeysHeader + "character,other_key,7,numeric,int-or-name\n"))
            {
                Check.ThrowsMatch(() => BuildTemp(fixture), "token 7 is the key 'other_key', not 'change_thing'");
            }
        });
    }
}
