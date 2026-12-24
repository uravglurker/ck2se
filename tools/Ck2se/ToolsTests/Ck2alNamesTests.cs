using System;
using System.IO;
using Ck2se.Tools;

namespace Ck2se.ToolsTests;

internal static class Ck2alNamesTests
{
    private const string Ledger =
        "# test ledger\n" +
        "id,band,kind,symbol,address\n" +
        "1,function,function,FUN_140000100,0x140000100\n" +
        "2,function,function,FUN_140000200,0x140000200\n" +
        "3,function,function,FUN_140000300,0x140000300\n" +
        "4,function,function,FUN_140000400,0x140000400\n" +
        "5,data,vtable,PTR_FUN_140001000,0x140001000\n" +
        "6,data,global,token_table_base,0x141000000\n" +
        "7,function,function,FUN_140000500,0x140000500\n";

    private const string MembersHeader =
        "entity,base,member,script,token_id,source,cs_type,default,path,get,set,access,status,get_witness,set_witness,locator,exemption,set_reason,note,alias\n";
    private const string NativeHeader =
        "entity,base,member,script,token_id,kind,shape,encoding,cs_type,writer,writer_slot,call,call_slot,value_field,operator_field,status,witness,locator,exemption,note\n";
    private const string VtableHeader =
        "vtable,slot,method_entry,method_name,storing_functions,class_name,class_source,vtable_label,own_length,boundary_source,start_source,method_func_id,method_name_source,method_size,method_excluded,method_locator,storing_ctor_functions,class_flags\n";
    private const string DispatchHeader =
        "key,token_id,group,dispatch,dispatch_detail,arm_target,class_name,name_confidence,evidence,factory,jmp_site,stub_size,stub_ctor,arm_target_effect,arm_target_trigger,note\n";
    private const string ScopeHeader = "key,token_id,group,vocabulary,dispatch,dedicated,class_name,slot,kind,kind_basis,locator,note\n";
    private const string GlobalsHeader = "address,name,source,kind\n";

    private const string CuratedHeader =
        "id,address,name,role,owner,keyword,type,params,signature,summary,source,confidence,provenance\n";

    private static string Row(
        long id, string address, string name = "", string role = "", string owner = "", string keyword = "",
        string type = "", string summary = "", string source = "", string confidence = "", string provenance = "")
    {
        return string.Join(",", id, address, name, role, owner, keyword, type, "", "", summary, source, confidence, provenance) + "\n";
    }

    private static string MakeTree(
        string? curated = null,
        string? members = null,
        string? native = null,
        string? vtables = null,
        string? dispatch = null,
        string? scope = null,
        string? globals = null)
    {
        string root = Temp.Dir("ck2alnames-");
        Temp.Write(Path.Combine(root, "ck2al", "gen", "ledger.csv"), Ledger);
        Temp.Write(Path.Combine(root, "ck2al", "gen", "globals.csv"),
            globals ?? (GlobalsHeader + "0x141000000,token_table_base,script VM token table base,global\n"));
        Temp.Write(Path.Combine(root, "ck2net", "gen", "base", "members.csv"), members ?? (MembersHeader));
        Temp.Write(Path.Combine(root, "ck2net", "gen", "base", "native-keys.csv"), native ?? (NativeHeader));
        Temp.Write(Path.Combine(root, "ck2net", "gen", "census", "vtable-classes.csv"), vtables ?? (VtableHeader));
        Temp.Write(Path.Combine(root, "ck2net", "gen", "census", "key-dispatch.csv"), dispatch ?? (DispatchHeader));
        Temp.Write(Path.Combine(root, "ck2net", "gen", "census", "scope-links-2026-11-30.csv"), scope ?? (ScopeHeader));
        if (curated != null)
        {
            Temp.Write(Path.Combine(root, "ck2al", "gen", "names.csv"), curated);
        }

        return root;
    }

    private static string MemberRow(string member, int witness, string? set = null)
    {
        return "character,Character," + member + ",age,1,runtime,int,,@0x1c:i32,raw," + (set ?? "bag") +
               ",get+set,proved," + witness + ",0,0x140000100#L7,,write-none,note,\n";
    }

    private static string NativeRow(string member, string script, string kind, string shape, string type, string address, string line)
    {
        return "character,Character," + member + "," + script + ",1," + kind + "," + shape + ",int," + type +
               "," + address + ",7," + address + ",12,0x60,0,proved," + address + "," + address + "#" + line + ",,note\n";
    }

    private static string VtableRow(string address, string methodEntry, string className, string locator)
    {
        return address + ",0," + methodEntry + ",FUN_140000300,," + className + ",assert,PTR_FUN_x,3,next-start,marker,3,ghidra,4,0," +
               locator + ",,\n";
    }

    private static string DispatchRow(string key, string address)
    {
        return key + ",1,effect,effect_switch,effect_arm," + address + ",,,tbl:effect/" + address + "; stub:alloc4;,trigger," +
               address + ",4," + address + ",,,\n";
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("names: mechanical columns from shipped tables and --check round-trip", () =>
        {
            string root = MakeTree(
                members: MembersHeader + MemberRow("Age", 1),
                native: NativeHeader + NativeRow("AbandonHeresyIs", "abandon_heresy", "command", "yes-no", "bool", "0x140000200", "L8"),
                vtables: VtableHeader + VtableRow("0x140001000", "0x140000300", "CTestThing", "0x140000300#L1-L1"));
            try
            {
                Check.Equal(0, ImportCk2alNames.Run(root, Array.Empty<string>()));
                string text = Temp.Read(Path.Combine(root, "ck2al", "gen", "names.csv"));
                Check.Match(text, "^" + System.Text.RegularExpressions.Regex.Escape(ImportCk2alNames.Header) + "\n");
                Check.Match(text, "\n1,0x140000100,Character\\.Age,field,Character,age,int,\\(\\),int Character\\.Age \\{ get; set; \\},,ck2net-member,1\\.0,0x140000100#L7\n");
                Check.Match(text, "\n2,0x140000200,Character\\.AbandonHeresyIs,command,Character,abandon_heresy,bool,\\(\\),bool Character\\.AbandonHeresyIs\\(\\),,ck2net-native,1\\.0,0x140000200#L8\n");
                Check.Match(text, "\n5,0x140001000,CTestThing,vtable,CTestThing,,,,,,ck2net-vtable,,0x140000300#L1-L1\n");
                Check.Match(text, "\n6,0x141000000,token_table_base,global,,,,,,,ck2al-globals,,0x141000000\n");
                Check.Equal(0, ImportCk2alNames.Run(root, new[] { "--check" }));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("names: C# member wins over KB name and KB class becomes owner", () =>
        {
            string curated = CuratedHeader +
                Row(2, "0x140000200", "CAbandonHeresyEffect", "engine", "CAbandonHeresyEffect", "abandon_heresy",
                    "", "", "kb-name", "0.85", "0x140000200") +
                Row(7, "0x140000500", "CEngineThing", "engine", "CEngineThing", "", "", "KB engine helper.",
                    "kb-name", "0.40", "0x140000500");
            string members = MembersHeader +
                "character,Character,AbandonHeresy,abandon_heresy,11475,runtime,,,,hand,refuse,hand,hand,2,0,0x140000200#L57,compound,no-mutator,virtual call on the member path,,\n";
            string root = MakeTree(curated: curated, members: members);
            try
            {
                Check.Equal(0, ImportCk2alNames.Run(root, Array.Empty<string>()));
                Check.Equal(0, ImportCk2alNames.Run(root, new[] { "--check" }));
                string text = Temp.Read(Path.Combine(root, "ck2al", "gen", "names.csv"));
                Check.Match(text, "\n2,0x140000200,Character\\.AbandonHeresy,effect,CAbandonHeresyEffect,abandon_heresy,,\\(\\),Character\\.AbandonHeresy\\(\\),,ck2net-member\\|kb-name,1\\.0,0x140000200#L57\n");
                Check.Match(text, "\n7,0x140000500,CEngineThing,engine,CEngineThing,,,,,KB engine helper\\.,kb-name,0\\.40,0x140000500\n");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("names: colliding KB name and vtable class name are not duplicated", () =>
        {
            string curated = CuratedHeader +
                Row(2, "0x140000200", "CTestThing", "", "CTestThing", "", "", "", "kb-name", "0.4", "0x140000200");
            string vtables = VtableHeader + VtableRow("0x140001000", "0x140000300", "CTestThing", "0x140000300#L1-L1");
            string root = MakeTree(curated: curated, vtables: vtables);
            try
            {
                Check.Equal(0, ImportCk2alNames.Run(root, Array.Empty<string>()));
                Check.Equal(0, ImportCk2alNames.Run(root, new[] { "--check" }));
                string text = Temp.Read(Path.Combine(root, "ck2al", "gen", "names.csv"));
                Check.Match(text, "\n2,0x140000200,,,CTestThing,,,,,,kb-name,0\\.4,0x140000200\n");
                Check.Match(text, "\n5,0x140001000,CTestThing,vtable,CTestThing,,,,,,ck2net-vtable,,0x140000300#L1-L1\n");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("names: dispatch keyword names a single-key arm and reports drift", () =>
        {
            string dispatch = DispatchHeader + DispatchRow("trait", "0x140000400");
            string root = MakeTree(dispatch: dispatch);
            try
            {
                Check.Equal(0, ImportCk2alNames.Run(root, Array.Empty<string>()));
                string path = Path.Combine(root, "ck2al", "gen", "names.csv");
                string text = Temp.Read(path);
                Check.Match(text, "\n4,0x140000400,trait,dispatch,,trait,,,,,ck2net-dispatch,,0x140000400\n");
                Temp.Write(path, text.Replace(",trait,dispatch,", ",changed,dispatch,"));
                Check.Equal(1, ImportCk2alNames.Run(root, new[] { "--check" }));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("names: validation refuses bad curated rows", () =>
        {
            void Expect(string curated, string pattern)
            {
                string root = MakeTree(curated: curated);
                try
                {
                    Check.ThrowsMatch(() => ImportCk2alNames.Run(root, new[] { "--check" }), pattern);
                }
                finally
                {
                    Directory.Delete(root, true);
                }
            }

            Expect(CuratedHeader + Row(99, "0x140000900", "Thing", "engine", "", "", "", "", "kb-name", "0.4", "0x140000900"), "unknown id");
            Expect(CuratedHeader + Row(7, "0x140000999", "Thing", "engine", "", "", "", "", "kb-name", "0.4", "0x140000500"), "address 0x140000999 differs");
            Expect(CuratedHeader + Row(7, "0x140000500", "FUN_140000500", "engine", "", "", "", "", "kb-name", "0.4", "0x140000500"), "invalid name");
            Expect(CuratedHeader + Row(7, "0x140000500", "Thing", "engine", "", "", "", "See artifact:" + "out" + "/x", "kb-name", "0.4", "0x140000500"), "banned text");
            Expect(CuratedHeader + Row(7, "0x140000500", "Thing", "engine", "", "", "", new string('a', 161), "kb-name", "0.4", "0x140000500"), "banned text|exceeds 160");
            Expect(CuratedHeader +
                Row(2, "0x140000200", "Shared", "engine", "", "", "", "", "kb-name", "0.4", "0x140000200") +
                Row(7, "0x140000500", "Shared", "engine", "", "", "", "", "kb-name", "0.4", "0x140000500"), "duplicate name");
            Expect(CuratedHeader + Row(7, "0x140000500", "Thing", "engine", "", "", "", "", "kb-name", "0.4", "out" + "/bad"), "invalid provenance");
            Expect(CuratedHeader + Row(7, "0x140000500", "Thing", "engine", "", "", "", "", "kb-name", "NaN", "0x140000500"), "invalid confidence");
            Expect(CuratedHeader + Row(7, "0x140000500", "Thing", "engine", "", "", "", "", "kb-name", "Infinity", "0x140000500"), "invalid confidence");
        });

        runner.Add("names: proved C# mechanical name keeps confidence 1.0 over a KB summary", () =>
        {
            string curated = CuratedHeader +
                Row(1, "0x140000100", "Character.AgeOld", "field", "Character", "age", "", "Reads the character age.",
                    "kb-name|kb-claim", "0.65", "0x140000100");
            string root = MakeTree(curated: curated, members: MembersHeader + MemberRow("Age", 1));
            try
            {
                Check.Equal(0, ImportCk2alNames.Run(root, Array.Empty<string>()));
                Check.Equal(0, ImportCk2alNames.Run(root, new[] { "--check" }));
                string text = Temp.Read(Path.Combine(root, "ck2al", "gen", "names.csv"));
                Check.Match(text, "\n1,0x140000100,Character\\.Age,field,Character,age,int,\\(\\),int Character\\.Age \\{ get; set; \\},Reads the character age\\.,ck2net-member\\|kb-name\\|kb-claim,1\\.0,0x140000100#L7\n");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}
