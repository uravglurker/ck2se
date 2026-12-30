using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.Linq;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public sealed class MemberRow
{
    public string Entity = "";
    public string BaseName = "";
    public string Member = "";
    public string Script = "";
    public string TokenId = "";
    public string Source = "";
    public string CsType = "";
    public string Default = "";
    public string Path = "";
    public string Get = "none";
    public string Set = "none";
    public string Access = "-";
    public string Status = "exempt";
    public string GetWitness = "0";
    public string SetWitness = "0";
    public string Locator = "";
    public string Exemption = "";
    public string SetReason = "";
    public string Note = "";
    public string Alias = "";

    public string Value(string column)
    {
        return column switch
        {
            "entity" => Entity,
            "base" => BaseName,
            "member" => Member,
            "script" => Script,
            "token_id" => TokenId,
            "source" => Source,
            "cs_type" => CsType,
            "default" => Default,
            "path" => Path,
            "get" => Get,
            "set" => Set,
            "access" => Access,
            "status" => Status,
            "get_witness" => GetWitness,
            "set_witness" => SetWitness,
            "locator" => Locator,
            "exemption" => Exemption,
            "set_reason" => SetReason,
            "note" => Note,
            "alias" => Alias,
            _ => "",
        };
    }
}

public sealed class CensusModel
{
    public string Kind = "bag";
    public string? Type;
    public string? Set;
    public string? SetReason;
    public string? Note;
    public string? Exemption;
    public string? Member;
    public string? Script;
    public string? Code;
}

public sealed class ImportRowsResult
{
    public Dictionary<string, string> CENSUS_ALIAS = new(StringComparer.Ordinal);
    public Dictionary<string, Row> CensusKinds = new(StringComparer.Ordinal);
    public List<Row> CensusRows = new();
    public List<Row> Content = new();
    public int ContentSkipped;
    public int KeptFieldRows;
    public List<string> MergedKeys = new();
    public int MergedRows;
    public List<Row> NamedNav = new();
    public HashSet<string> NavKeys = new(StringComparer.Ordinal);
    public List<Row> NavSwitches = new();
    public int NonDefinition;
    public int OverridesApplied;
    public List<MemberRow> Rows = new();
    public List<Row> Runtime = new();
    public List<Row> RuntimeEvidence = new();
    public int SharedApplied;
    public List<Row> SharedPaths = new();
    public Dictionary<string, int> StepCounts = new(StringComparer.Ordinal);
    public List<Row> UnnamedNav = new();
}

public static class ImportBaseMembersRows
{
    private static readonly Regex CensusDecomp = new(
        "(?:artifact:)?(?:[^\\s#;,]*[/])?(0x[0-9a-fA-F]+)(?:_FUN_[0-9a-fA-F]+\\.c)?#L([0-9]+)(?:-L([0-9]+))?", RegexOptions.Compiled);

    private static readonly Regex SeedPath = new(
        "^(@0x[0-9a-f]+\\*)*@0x[0-9a-f]+:(i8|u8|i16|u16|i32|u32|i64|u64|f32|ptr|enum)(&(0x)?[0-9a-f]+|%year)?$",
        RegexOptions.Compiled);

    private static MemberRow Blank(string source, string script, string tokenId)
    {
        return new MemberRow
        {
            Entity = "",
            BaseName = "",
            Member = "",
            Script = script,
            TokenId = tokenId,
            Source = source,
            CsType = "",
            Default = "",
            Path = "",
            Get = "none",
            Set = "none",
            Access = "-",
            Status = "exempt",
            GetWitness = "0",
            SetWitness = "0",
            Locator = "",
            Exemption = "",
            SetReason = "",
            Note = "",
            Alias = "",
        };
    }

    private static string AddressOfPath(string text)
    {
        return Regex.Replace(text, "&(?:0x)?[0-9a-fA-F]+$", "");
    }

    private static Dictionary<string, CensusModel> BuildCensusModel()
    {
        var model = new Dictionary<string, CensusModel>(StringComparer.Ordinal);
        void Add(string key, CensusModel value)
        {
            model[key] = value;
        }

        Add("id", new CensusModel
        {
            Kind = "hand", Type = "string", Set = "refuse", SetReason = "no-mutator",
            Note = "census status inferred: the loader reads id before the child walk and the store into +0x14 was not isolated, so Id is hand and refuses; the loader files the event under the id the host assigns",
        });
        Add("desc", new CensusModel
        {
            Kind = "bag", Type = "string",
            Note = "a loc key, or a list of weighted 0xd0 entry blocks ({ trigger text picture }); the entry class has no decompiled body (0x1406C6560, method_size 0), so this member carries the loc key and desc.text/desc.trigger/desc.picture are unknown-type",
        });
        Add("title", new CensusModel
        {
            Kind = "bag", Type = "string",
            Note = "a loc key, or a list of weighted 0xd0 entry blocks ({ trigger text }); the entry class has no decompiled body (0x1406C6560), so this member carries the loc key and title.text/title.trigger are unknown-type",
        });
        Add("picture", new CensusModel
        {
            Kind = "bag", Type = "string",
            Note = "a gfx name, or a list of weighted 0xd0 entry blocks ({ trigger picture }); the entry class has no decompiled body (0x1406C6560), so this member carries the name and picture.* are unknown-type",
        });
        Add("option", new CensusModel
        {
            Kind = "hand", Type = "IList<EventOption>", Exemption = "container", Member = "Options",
            Note = "a vector of 0x1b8 option objects at event+0x150; each entry is its own block (EventOption), so the parent carries the list and the Option body appends one",
        });
        Add("only_men", new CensusModel
        {
            Kind = "hand", Type = "EventGender", Script = "only_men|only_women", Member = "Gender",
            Note = "one 2-bit field at +0x2bc bits 18-19: only_men clears both bits (0), only_women writes 01 (1), and the ctor leaves 11 (3), so the field is one enum and not two bools; the two spellings are not aliases - each names one value - so the setter is hand and refuses Both (no key writes it, it is the ctor default)",
        });
        Add("only_capable", new CensusModel
        {
            Kind = "bag", Type = "bool", Script = "only_capable|capable_only",
            Note = "0x2d18 and 0x2d19 share one arm and write +0x2c2 bit1, so capable_only is the same field under the other spelling",
        });
        Add("desc.text", new CensusModel
        {
            Kind = "hand", Type = "IList<EventTextEntry>", Member = "DescEntries",
            Script = "desc.text|desc.trigger|desc.picture", Exemption = "container",
            Note = "the list form of desc: a vector of 0xd0 weighted entries at event+0x108, each { trigger text picture }; the entry class 0x1406C6560 (vtable 0x141062020 slot 4) has method_size 0, so the entry's slots are a hand record",
        });
        Add("title.text", new CensusModel
        {
            Kind = "hand", Type = "IList<EventTextEntry>", Member = "TitleEntries",
            Script = "title.text|title.trigger", Exemption = "container",
            Note = "the list form of title: the same 0xd0 entry class at event+0x120, each { trigger text }; the entry parser has no decompiled body, so the entries are a hand record",
        });
        Add("picture.picture", new CensusModel
        {
            Kind = "hand", Type = "IList<EventTextEntry>", Member = "PictureEntries",
            Script = "picture.picture|picture.trigger", Exemption = "container",
            Note = "the list form of picture: the same 0xd0 entry class at event+0x138, each { trigger picture }; the entry parser has no decompiled body, so the entries are a hand record",
        });
        Add("mean_time_to_happen", new CensusModel
        {
            Kind = "hand", Type = "EventTimeBlock",
            Note = "one CEventModifier object at +0x168 with the flag at +0x2c0 bit0; the four scalars are the MeanTimeToHappen* members and the entry list is MeanTimeToHappenModifier. Declaring it beside weight_multiplier is a scripting error the engine reports",
        });
        Add("weight_multiplier", new CensusModel
        {
            Kind = "hand", Type = "EventTimeBlock",
            Note = "the same object and flag as mean_time_to_happen (+0x168), reached by the other spelling; the scalars are the WeightMultiplier* members",
        });
        Add("weight_multiplier.factor", new CensusModel
        {
            Kind = "bag", Type = "int",
            Note = "the census spells this row float; the body stores atoi() into an int at modifier+0x88 (0x14082ed00#L48-L49), so the member is int like months, days and years",
        });
        Add("mean_time_to_happen.modifier", new CensusModel
        {
            Kind = "hand", Type = "IList<EventTimeModifier>", Exemption = "container",
            Note = "a vector of 0x68 entries at modifier+0x10; the entry parser 0x14082C6F0 is dumped and its factor is an int at entry+0x60 (thousandths, default 1000), so the hand collection carries a typed entry",
        });
        Add("weight_multiplier.modifier", new CensusModel
        {
            Kind = "hand", Type = "IList<EventTimeModifier>", Exemption = "container",
            Note = "the same 0x68 entry vector at modifier+0x10 as mean_time_to_happen.modifier",
        });
        Add("offmap", new CensusModel
        {
            Kind = "hand", Type = "string",
            Note = "a block of one child keyword: allow sets +0x2bc bit15 and only clears bits 14-15, so the member records the keyword and the engine maps it",
        });
        Add("option.name", new CensusModel
        {
            Kind = "hand", Type = "string", Set = "hand", Member = "Text",
            Note = "census status proved: token 0x1b is the script key name (one token table, record 6 = {0x1b, name}); the store is the loc-key entry on the names vector at +0x160",
        });
        Add("option.trigger", new CensusModel
        {
            Kind = "hand", Type = "Func<Character, bool>?", Note = "the clause at option+0xa0; the body is the hand partial",
        });
        Add("option.ai_chance", new CensusModel
        {
            Kind = "hand", Type = "DecisionScore",
            Note = "the weighted CEventModifier block at option+0x10 (ctor 0x1406C5140#L15-L17, vtable 0x141072238). Its factor is a 1.0-scale float at block+0x88: the ctor stores 0x3F800000 and the class parser FUN_14082EEE0 (vtable 0x141072238 slot 4) reads `factor` with sscanf %f into +0x88 - NOT the atoi int of the mean_time_to_happen/weight_multiplier class (vtable 0x141004720 slot 4 = FUN_14082ED00), which writes an int at the same offset. The 0x68 entries at block+0x10 carry their factor as an int in thousandths at entry+0x60",
        });
        Add("option.ai_chance.factor", new CensusModel
        {
            Kind = "exempt", Code = "block-field",
            Note = "the factor is a field of the ai_chance block, carried by EventOption.AiChance.Factor (1.0-scale float); the option surface emits no separate member",
        });
        Add("option.ai_chance.modifier", new CensusModel
        {
            Kind = "exempt", Code = "block-field",
            Note = "the entries are a field of the ai_chance block, carried by EventOption.AiChance.Modifier; the option surface emits no separate member",
        });
        Add("option.tooltip_info", new CensusModel
        {
            Kind = "exempt", Code = "deferred",
            Note = "the block of one child at option+0x198/+0x1a8 is a proved slot, but the host has no builder for it; no member is emitted until the host implements it",
        });
        Add("option.original_recipient_only", new CensusModel { Kind = "bag", Type = "bool" });
        Add("option.<any effect key>", new CensusModel
        {
            Kind = "hand", Type = "Action<Character>?", Member = "Effect",
            Note = "every other key inside an option reaches the default arm and is compiled into the option's effect body at option+0x100, so the option has no closed key set and the body is the hand member",
        });
        Add("immediate", new CensusModel
        {
            Kind = "exempt", Code = "deferred",
            Note = "event+0xe0 is a 0x1B8 CEventOption object the parser builds; the host's option builder has no textless immediate path, so the member waits for a host builder",
        });
        Add("after", new CensusModel
        {
            Kind = "exempt", Code = "deferred",
            Note = "event+0xe8 is the same 0x1B8 CEventOption object as immediate; the host has no builder for it",
        });
        Add("major_trigger", new CensusModel
        {
            Kind = "exempt", Code = "deferred",
            Note = "the clause at event+0x100 is read only from parsed content; the host has no builder for it",
        });
        Add("fail_trigger_effect", new CensusModel
        {
            Kind = "exempt", Code = "deferred",
            Note = "the body at event+0xf0 is read only from parsed content; the host has no builder for it",
        });
        Add("portrait", new CensusModel
        {
            Kind = "exempt", Code = "deferred",
            Note = "the character id at event+0x90 is a parsed scope handle; the host has no builder for it",
        });
        Add("quest_target", new CensusModel
        {
            Kind = "exempt", Code = "deferred",
            Note = "the character id at event+0x40 is a parsed scope handle; the host has no builder for it",
        });
        Add("effect", new CensusModel
        {
            Kind = "hand", Type = "Action<Character>?", Note = "the clause at decision+0x4e8; the body is the hand partial",
        });
        Add("potential", new CensusModel
        {
            Kind = "hand", Type = "Func<Character, bool>?", Note = "the clause at decision+0x3b8",
        });
        Add("allow", new CensusModel
        {
            Kind = "hand", Type = "Func<Character, bool>?", Note = "the clause at decision+0x428",
        });
        Add("ai_will_do", new CensusModel
        {
            Kind = "hand", Type = "DecisionScore",
            Note = "the weighted CEventModifier at decision+0x608 (ctor 0x140464340#L45-L48, vtable 0x141072238): base float 1.0 at block+0x88, base trigger CClause at block+0x28, 0x68 entries at block+0x10; the engine's evaluation is FUN_14082EA90",
        });
        Add("revoke_allowed", new CensusModel
        {
            Kind = "hand", Type = "Func<Character, bool>?", Note = "the clause at decision+0x488",
        });
        Add("from_potential", new CensusModel
        {
            Kind = "hand", Type = "Func<Character, bool>?",
            Note = "the clause at decision+0x3a8 (token 0x2ec5): the parser lazily builds a 0x60 pre-trigger block and stores the pointer; the engine evaluates it in the deciding character's scope before it enumerates any target (0x14040FEE0#L562-L572), and its own validator warns 'use potential instead' when filter is 0, i.e. the decision has no target (0x140466EC0#L19-L21); the host refuses a target slot on the plain decisions block outright, so the member belongs with a Section the engine offers per target",
        });
        Add("third_party_potential", new CensusModel
        {
            Kind = "hand", Type = "Func<Character, bool>?",
            Note = "the clause at decision+0x3b0 (token 0x35b4): the same lazy 0x60 pre-trigger block as from_potential, stored as a pointer (0x140466370#L329-L339)",
        });
        Add("third_party_allow", new CensusModel
        {
            Kind = "hand", Type = "Func<Character, bool>?",
            Note = "the inline 0x60 pre-trigger block at decision+0x3c8 (token 0x35b5), the ctor's own object, so the clause joins its children at +0x3d8 (0x140466370#L340-L342)",
        });
        Add("third_party_score", new CensusModel
        {
            Kind = "hand", Type = "DecisionScore",
            Note = "the weighted block at decision+0x728 (token 0x35ba): class vtable 0x141004720, the same 0x90 shape and the same evaluation (0x14082EA90) as ai_will_do, but its parser 0x14082ED00 writes an int factor at +0x88 where ai_will_do's 0x14082EEE0 writes a float (0x140466370#L354-L356)",
        });
        Add("ai_acceptance", new CensusModel
        {
            Kind = "hand", Type = "AcceptanceScore",
            Note = "the weighted block at decision+0x7b8 (token 0x36b0, the decompiler prints the case as decimal 14000): class vtable 0x14102C698, base factor int at +0x88, yes_threshold at +0x90 and show_maybe_for_human at +0x94 over the shared 0x68 entries, evaluated by the same 0x14082EA90 (0x14046D9C0#L10-L24, 0x140466370#L380-L382)",
        });
        Add("section", new CensusModel
        {
            Kind = "hand", Type = "DecisionSection", Member = "Section",
            Note = "the section key files a decision in one of the fourteen manager vector pairs and sets the object's own section byte; the member is the token the loader dispatches on, and the scoped registration (ABI 124) places the decision in that pair",
        });
        Add("<any other key>", new CensusModel
        {
            Kind = "hand", Type = "", Member = "Modifier",
            Note = "a key no arm claims is read as a modifier name (decision+0x328 list) or a trait, so the decision key set is not closed; the hand method records the name and value",
        });
        return model;
    }

    private static CensusModel? CensusShape(string type)
    {
        if (type == "bool" || type.StartsWith("bool (", StringComparison.Ordinal))
        {
            return new CensusModel { Kind = "bag", Type = "bool" };
        }

        if (type == "int" || type.StartsWith("int (", StringComparison.Ordinal))
        {
            return new CensusModel { Kind = "bag", Type = "int" };
        }

        if (type == "float")
        {
            return new CensusModel { Kind = "bag", Type = "float" };
        }

        if (type.StartsWith("date", StringComparison.Ordinal))
        {
            return new CensusModel { Kind = "bag", Type = "int" };
        }

        if (type.StartsWith("loc-key", StringComparison.Ordinal) || type == "gfx name" ||
            type == "sound name" || type.StartsWith("dlc name", StringComparison.Ordinal) ||
            type.StartsWith("flag name", StringComparison.Ordinal) || type == "enum (scope name)" ||
            type.StartsWith("religion", StringComparison.Ordinal) || type.StartsWith("culture", StringComparison.Ordinal))
        {
            return new CensusModel { Kind = "bag", Type = "string" };
        }

        if (type == "char id")
        {
            return new CensusModel { Kind = "hand", Type = "Character" };
        }

        if (type == "id-key")
        {
            return new CensusModel { Kind = "hand", Type = "string" };
        }

        if (type == "clause")
        {
            return new CensusModel { Kind = "hand", Type = "Func<Character, bool>?" };
        }

        if (type.StartsWith("block (effect container", StringComparison.Ordinal))
        {
            return new CensusModel { Kind = "hand", Type = "Action<Character>?" };
        }

        return null;
    }

    private static string CensusKey(string script)
    {
        return string.Concat(script.Split('.').Select(ToolCommon.Pascal));
    }

    public static ImportRowsResult BuildRows(ImportBaseMembersSources sources)
    {
        var rows = new List<MemberRow>();
        var stepCounts = new Dictionary<string, int>(StringComparer.Ordinal);
        void Push(string step, MemberRow row)
        {
            rows.Add(row);
            stepCounts[step] = (stepCounts.TryGetValue(step, out int current) ? current : 0) + 1;
        }

        List<Row> navRows = sources.ParseCsv(sources.NavPath, "ck2net/gen/census/scope-links-2026-11-30.csv");
        List<Row> navSwitches = navRows.Where(row => sources.Text(row, "dispatch") == "nav-switch").ToList();
        List<Row> unnamedNav = navSwitches.Where(row => sources.Text(row, "key") == "" || sources.Text(row, "key").StartsWith("(unnamed", StringComparison.Ordinal)).ToList();
        List<Row> namedNav = navSwitches.Where(row => !unnamedNav.Contains(row)).ToList();
        if (unnamedNav.Count != 1)
        {
            ImportBaseMembersSources.Fail("scope-links: expected exactly one unnamed nav row, found " + unnamedNav.Count);
        }

        if (namedNav.Count != 163)
        {
            ImportBaseMembersSources.Fail("scope-links: expected 163 named nav rows, found " + namedNav.Count);
        }

        var navKeys = new HashSet<string>(namedNav.Select(row => sources.Required(row, "key")), StringComparer.Ordinal);

        foreach (Row row in namedNav)
        {
            string key = sources.Required(row, "key");
            string token = sources.Text(row, "token_id");
            string? locator = sources.DecompTermOf(sources.Text(row, "locator"));
            if (locator == null)
            {
                ImportBaseMembersSources.Fail("scope-links row " + row.Line + ": locator '" + sources.Text(row, "locator") + "' is not a decomp body line");
            }

            long? address = sources.AddressOf(locator);
            string kind = sources.Text(row, "kind");
            string? target = ImportBaseMembersSources.NavTarget.TryGetValue(kind, out string? targetValue) ? targetValue : null;
            MemberRow output = Blank("link", key, token);
            output.Locator = locator;
            output.Note = sources.Text(row, "note");
            if (target == null)
            {
                if (kind != "unknown")
                {
                    ImportBaseMembersSources.Fail("scope-links row " + row.Line + ": kind '" + kind + "' is neither an ABI kind nor 'unknown'");
                }

                output.Exemption = "no-slot";
                Push("1 nav no-slot", output);
                continue;
            }

            output.Entity = "character";
            if (!sources.BaseByEntity.TryGetValue("character", out string? characterBase))
            {
                ImportBaseMembersSources.Fail("bases.csv: no row for entity character");
            }

            output.BaseName = characterBase;
            output.Member = ToolCommon.Pascal(key);
            output.CsType = target;
            output.Get = "hand";
            output.Set = "refuse";
            output.Access = "hand";
            output.Status = "hand";
            output.GetWitness = sources.WitnessOf(address!.Value, "scope-links '" + key + "'").ToString();
            output.Exemption = "scope-link";
            output.SetReason = "no-mutator";
            Push("1 nav link", output);
        }

        List<Row> runtimeEvidence = sources.ParseCsv(sources.RuntimePath, "ck2net/gen/census/runtime-members-2026-11-30.csv");
        const string otherFactory = "default arm (other factory)";
        bool IsOtherFactory(Row row)
        {
            return sources.Text(row, "note").StartsWith(otherFactory, StringComparison.Ordinal);
        }

        var runtimeByKey = new Dictionary<string, List<Row>>(StringComparer.Ordinal);
        var runtimeOrder = new List<string>();
        foreach (Row row in runtimeEvidence)
        {
            string key = sources.Required(row, "key");
            if (!runtimeByKey.TryGetValue(key, out List<Row>? list))
            {
                list = new List<Row>();
                runtimeByKey[key] = list;
                runtimeOrder.Add(key);
            }

            list.Add(row);
        }

        var runtime = new List<Row>();
        var mergedKeys = new List<string>();
        int mergedRows = 0;
        int keptFieldRows = 0;
        foreach (string key in runtimeOrder)
        {
            List<Row> evidence = runtimeByKey[key];
            if (evidence.Count == 1)
            {
                runtime.Add(evidence[0]);
                continue;
            }

            List<Row> fieldRows = evidence.Where(row => sources.Text(row, "path") != "" && sources.Text(row, "member") != "").ToList();
            Row keep;
            if (fieldRows.Count > 0)
            {
                keep = fieldRows.FirstOrDefault(row => !IsOtherFactory(row)) ?? fieldRows[0];
                keptFieldRows += 1;
            }
            else
            {
                keep = evidence.FirstOrDefault(row => !IsOtherFactory(row)) ?? evidence[0];
            }

            List<string> mergedNotes = new() { sources.Text(keep, "note") };
            foreach (Row row in evidence.Where(row => !ReferenceEquals(row, keep)))
            {
                string klass = sources.Text(row, "class");
                mergedNotes.Add("other factory class " + (klass != "" ? klass : "(none)") + " at " + sources.CitedLine(row));
            }

            Row merged = keep.CloneWith("note", string.Join("; ", mergedNotes.Where(note => note != "")));
            runtime.Add(merged);
            mergedKeys.Add(key);
            mergedRows += evidence.Count - 1;
        }

        foreach (Row row in runtime)
        {
            string key = sources.Required(row, "key");
            string token = sources.Text(row, "token_id");
            if (navKeys.Contains(key))
            {
                continue;
            }

            string status = sources.Required(row, "status");
            MemberRow output = Blank("runtime", key, token);
            output.Note = sources.Text(row, "note");

            if (status != "proved")
            {
                output.Locator = sources.CitedLine(row);
                output.Exemption = "unattributed";
                if (token == "")
                {
                    const string tokenNote = "token_id is empty: the key has no token in key-token-map.csv";
                    output.Note = output.Note == "" ? tokenNote : output.Note + "; " + tokenNote;
                }

                Push("2 runtime unknown", output);
                continue;
            }

            output.Locator = sources.RuntimeProvingLine(row);
            Match pathMatch = Regex.Match(sources.Text(row, "path"), "^[A-Za-z_][A-Za-z0-9_]*");
            string pathRoot = pathMatch.Success ? pathMatch.Value : "";
            if (pathRoot != "" && pathRoot != "character")
            {
                ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": path root '" + pathRoot +
                    "' is not the character root, and a row that leaves it is an exemption this mapping has no code for - report this row");
            }

            string entity = pathRoot == "" ? "" : "character";
            output.Entity = entity;
            if (entity != "")
            {
                if (!sources.BaseByEntity.TryGetValue(entity, out string? baseName))
                {
                    ImportBaseMembersSources.Fail("bases.csv: no row for entity " + entity);
                }

                output.BaseName = baseName;
            }
            else
            {
                output.BaseName = "";
            }

            output.Member = ToolCommon.Pascal(key);
            output.CsType = sources.Text(row, "cs_type");
            output.GetWitness = sources.WitnessOf(sources.AddressOf(output.Locator)!.Value, "runtime '" + key + "'").ToString();

            string semantics = sources.Required(row, "semantics");
            string shape = sources.Required(row, "shape");
            if (semantics == "relationship")
            {
                output.Get = "hand";
                output.Set = "refuse";
                output.Access = "hand";
                output.Status = "hand";
                output.Exemption = "compound";
                output.SetReason = "no-mutator";
                Push("3 runtime relationship", output);
                continue;
            }

            if (semantics == "calls-engine" || shape == "complex")
            {
                output.Get = "hand";
                output.Set = "refuse";
                output.Access = "hand";
                output.Status = "hand";
                output.Exemption = "compound";
                output.SetReason = "no-mutator";
                Push("4 runtime calls/complex", output);
                continue;
            }

            if (shape != "simple" && shape != "write")
            {
                ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": proved row '" + key + "' has shape '" + shape +
                    "' and semantics '" + semantics + "', which no step of 10.4 assigns");
            }

            output.Path = sources.RuntimePathOfRow(row);
            output.Get = "raw";
            output.Access = "get+set";
            output.Status = "proved";
            string rw = sources.Required(row, "rw");
            if (rw == "w")
            {
                if (ToolCommon.JsNumber(sources.Text(row, "width")) == 8)
                {
                    output.Set = "refuse";
                    output.SetWitness = "0";
                    output.SetReason = "no-mutator";
                    const string reason = "the store writes a pointer (8 bytes), not a scalar: a raw set would skip the engine's write";
                    output.Note = output.Note == "" ? reason : output.Note + "; " + reason;
                }
                else
                {
                    output.Set = "raw";
                    output.SetWitness = output.GetWitness;
                }
            }
            else if (rw == "r")
            {
                output.Set = "refuse";
                output.SetWitness = "0";
                output.SetReason = "write-none";
            }
            else
            {
                ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": proved simple row '" + key + "' has rw '" + rw + "'");
            }

            Push("5 runtime simple/write", output);
        }

        List<Row> content = sources.ParseCsv(sources.ContentPath, "ck2net/gen/census/content-fields-2026-11-30.csv");
        int contentSkipped = 0;
        foreach (Row row in content)
        {
            string status = sources.Required(row, "status");
            if (status == "kind-summary" || status == "no-handler-found")
            {
                contentSkipped += 1;
                continue;
            }

            string kind = sources.Required(row, "kind");
            string key = sources.Required(row, "key");
            if (!sources.EntityByContentKind.TryGetValue(kind, out string? entity))
            {
                ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": kind '" + kind + "' has no bases.csv content_kind");
            }

            MemberRow output = Blank("content", key, "0");
            output.Entity = entity;
            output.BaseName = sources.BaseByEntity[entity];
            output.Locator = sources.ContentProvingLine(row);
            if (sources.IdentityByEntity[entity] == "Name" && key == "name")
            {
                output.Exemption = "identity-surface";
                const string reason = "the key is the kind's identity, declared once in bases.csv (identity=Name) and carried by the Base's Name surface";
                output.Note = output.Note == "" ? reason : output.Note + "; " + reason;
                Push("6 content identity", output);
                continue;
            }

            output.Note = sources.Text(row, "note");
            if (status == "unresolved")
            {
                output.Exemption = "unattributed";
                Push("7 content unresolved", output);
                continue;
            }

            if (status != "partial" && status != "proved")
            {
                ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": status '" + status + "' is not a content field status");
            }

            string censusType = sources.Text(row, "type");
            ContentType? type;
            if (censusType.StartsWith("enum:", StringComparison.Ordinal))
            {
                string enumName = censusType.Substring("enum:".Length);
                if (!sources.EnumOwned.Contains(enumName))
                {
                    ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": enum '" + enumName +
                        "' is not in ck2net/gen/enums.csv; add it to base/enums.csv");
                }

                type = new ContentType { Cs = ToolCommon.Pascal(enumName), Terminal = "enum", Width = 4 };
            }
            else if (!ImportBaseMembersSources.ContentTypes.TryGetValue(censusType, out type))
            {
                type = null;
            }

            if (type == null)
            {
                ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": type '" + censusType + "' is not in the content type table");
            }

            if (censusType == "vector")
            {
                output.Exemption = "unknown-type";
                const string reason = "the offset holds a std::vector (0x18 header, built by the list push) whose element type the census does not name: no member is emitted until the element type is typed";
                output.Note = output.Note == "" ? reason : output.Note + "; " + reason;
                Push("content vector unknown-type", output);
                continue;
            }

            if (type.Cs == "")
            {
                output.Exemption = "unknown-type";
                string reason = "the census names no type for this field (" + (censusType == "" ? "empty" : censusType) + "): a gap to type";
                output.Note = output.Note == "" ? reason : output.Note + "; " + reason;
                Push("content unknown-type", output);
                continue;
            }

            output.Member = ToolCommon.Pascal(key);
            output.CsType = type.Cs;
            output.Default = sources.ContentDefault(kind, key, type);
            output.Get = "bag";
            output.Access = "get+set";
            long handler = ToolCommon.ParseIntHex(sources.Required(row, "handler"));
            long witnessAddress = sources.AddressOf(output.Locator) ?? handler;
            long? ctor = sources.CtorByKind.TryGetValue(kind, out long? ctorValue) ? ctorValue : null;
            if (witnessAddress != handler && witnessAddress != ctor)
            {
                ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": the proving line is in " + ImportBaseMembersSources.Hex(witnessAddress) +
                    ", which is neither the handler " + ImportBaseMembersSources.Hex(handler) + " nor the kind ctor " +
                    (ctor == null ? "unknown" : ImportBaseMembersSources.Hex(ctor.Value)));
            }

            output.GetWitness = sources.WitnessOf(witnessAddress, "content '" + kind + "/" + key + "'").ToString();
            string offset = sources.Text(row, "offset");
            if (type.Terminal != null)
            {
                double width = ToolCommon.JsNumber(sources.Text(row, "width"));
                if (type.Width != null && width != type.Width)
                {
                    ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": type " + censusType + " has width " +
                        ToolCommon.JsNumberToString(width) + ", not " + type.Width);
                }

                if (!Regex.IsMatch(offset, "^0x[0-9a-fA-F]+$"))
                {
                    ImportBaseMembersSources.Fail(row.Source + " row " + row.Line + ": scalar " + censusType + " has offset '" + offset + "'");
                }

                output.Path = "@" + offset + ":" + type.Terminal;
            }

            if (status == "partial")
            {
                output.Status = "inferred";
                output.Set = "refuse";
                output.SetReason = sources.Text(row, "type") == "embedded-clause" ? "derived" : "no-mutator";
                Push("8 content partial", output);
                continue;
            }

            output.Status = "proved";
            output.Set = "bag";
            Push("9 content proved", output);
        }

        var censusKinds = new Dictionary<string, Row>(StringComparer.Ordinal);
        var censusKindOrder = new List<string>();
        foreach (Row row in sources.ContentKinds)
        {
            string name = sources.Required(row, "name");
            if (!censusKinds.ContainsKey(name))
            {
                censusKindOrder.Add(name);
            }

            censusKinds[name] = row;
        }

        foreach (string kind in sources.EntityByContentKind.Keys)
        {
            if (!censusKinds.ContainsKey(kind))
            {
                ImportBaseMembersSources.Fail("bases.csv: content_kind '" + kind + "' is not a census kind");
            }
        }

        int nonDefinition = 0;
        foreach (string kind in censusKindOrder)
        {
            Row census = censusKinds[kind];
            if (sources.EntityByContentKind.ContainsKey(kind))
            {
                continue;
            }

            if (!sources.OverrideByKey.TryGetValue("content\0-\0" + kind, out Row? overrideRow) ||
                sources.Text(overrideRow, "exemption") != "not-a-field")
            {
                ImportBaseMembersSources.Fail("census kind '" + kind + "' has no bases.csv content_kind and no non-definition exemption row (overrides.csv, entity '-', exemption not-a-field)");
            }

            overrideRow.Applied = true;
            MemberRow output = Blank("content", kind, "");
            output.Locator = "ck2net/gen/census/content-kinds-2026-11-30.csv#L" + census.Line;
            output.Exemption = "not-a-field";
            output.Note = sources.Text(overrideRow, "note");
            Push("6 content kind exemption", output);
            nonDefinition += 1;
        }

        const string censusSource = "ck2net/gen/census/events-decisions-2026-12-01.csv";
        var censusAlias = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            ["capable_only"] = "only_capable",
            ["only_women"] = "only_men",
            ["desc.trigger"] = "desc.text",
            ["desc.picture"] = "desc.text",
            ["title.trigger"] = "title.text",
            ["picture.trigger"] = "picture.picture",
        };
        Dictionary<string, CensusModel> censusModel = BuildCensusModel();

        List<Row> censusRows = sources.ParseCsv(sources.CensusPath, censusSource);
        sources.RequireColumns(censusRows, new[] { "family", "block", "key", "type", "slot", "parser", "locator", "status", "note" }, censusSource);

        string CensusLocator(Row row)
        {
            string text2 = sources.Text(row, "locator");
            var terms = new List<string>();
            foreach (Match match in CensusDecomp.Matches(text2))
            {
                terms.Add(match.Groups[1].Value + "#L" + match.Groups[2].Value +
                          (match.Groups[3].Success ? "-L" + match.Groups[3].Value : ""));
            }

            if (terms.Count > 0)
            {
                return string.Join("; ", terms);
            }

            return Regex.Replace(Regex.Replace(text2, "^artifact:", ""), "; artifact:", "; ");
        }

        long? CensusAddress(string locator)
        {
            long? first = null;
            foreach (Match match in Regex.Matches(locator, "(?:^|; )(?:artifact:)?(?:[^#;]*[/])?0x([0-9a-fA-F]+)(?:_FUN_|#L)"))
            {
                long address = ToolCommon.ParseIntHex(match.Groups[1].Value);
                first ??= address;
                if (sources.HasWitness(address))
                {
                    return address;
                }
            }

            return first;
        }

        foreach (Row row in censusRows)
        {
            string family = sources.Text(row, "family");
            string key = sources.Text(row, "key");
            string type = sources.Text(row, "type");
            string status = sources.Text(row, "status");
            if (type == "block-kind" || type == "directive")
            {
                continue;
            }

            string where = censusSource + " row " + row.Line + " (" + family + "/" + key + ")";
            string? baseFamily = family == "events" ? "event" : family == "decisions" ? "decision" : null;
            if (baseFamily == null)
            {
                ImportBaseMembersSources.Fail(where + ": family '" + family + "' is not events or decisions");
            }

            if (censusAlias.ContainsKey(key))
            {
                continue;
            }

            string entity = baseFamily;
            string script = key;
            if (key.StartsWith("option.", StringComparison.Ordinal))
            {
                entity = "event_option";
                script = key.Substring("option.".Length);
            }

            CensusModel? shape;
            if (!censusModel.TryGetValue(key, out shape))
            {
                shape = status == "no-static-answer"
                    ? new CensusModel
                    {
                        Kind = "exempt", Code = "unknown-type",
                        Note = "census status no-static-answer: " + sources.Text(row, "parser") +
                               " is the owner and it has no decompiled body (vtable method_size 0), so no slot and no type can be read",
                    }
                    : CensusShape(type);
            }

            if (shape == null)
            {
                ImportBaseMembersSources.Fail(where + ": census type '" + type + "' has no classification");
            }

            if (status != "proved" && status != "no-static-answer" && status != "inferred")
            {
                ImportBaseMembersSources.Fail(where + ": census status '" + status + "' is not proved, inferred or no-static-answer");
            }

            MemberRow output = Blank("content", script, "0");
            output.Entity = entity;
            if (!sources.BaseByEntity.TryGetValue(entity, out string? baseName))
            {
                ImportBaseMembersSources.Fail(where + ": bases.csv has no entity '" + entity + "'");
            }

            output.BaseName = baseName;
            output.Locator = CensusLocator(row);
            var notes = new List<string> { sources.Text(row, "note"), shape.Note ?? "" };
            output.Note = string.Join("; ", notes.Where(note => note != ""));
            if (shape.Kind == "exempt")
            {
                output.Exemption = shape.Code ?? "";
                output.Locator = output.Locator == "" ? censusSource + "#L" + row.Line : output.Locator;
                Push("10 census exemption", output);
                continue;
            }

            output.Member = shape.Member ?? CensusKey(script);
            if (!Regex.IsMatch(output.Member, "^[A-Z][A-Za-z0-9_]*$"))
            {
                ImportBaseMembersSources.Fail(where + ": script '" + script + "' does not produce a member name");
            }

            output.CsType = shape.Type ?? "";
            if (shape.Script != null)
            {
                output.Script = shape.Script;
            }

            long? address = CensusAddress(output.Locator);
            if (address != null)
            {
                output.GetWitness = sources.WitnessOf(address.Value, "census '" + key + "'").ToString();
            }

            if (shape.Kind == "hand")
            {
                output.Get = "hand";
                output.Set = shape.Set ?? "hand";
                output.Access = "hand";
                output.Status = "hand";
                output.Exemption = shape.Set == "refuse" ? "compound" : (shape.Exemption ?? "compound");
                if (shape.Set == "refuse")
                {
                    output.SetReason = shape.SetReason ?? "no-mutator";
                }

                Push("10 census hand", output);
                continue;
            }

            output.Get = "bag";
            output.Set = "bag";
            output.Access = "get+set";
            output.Status = "proved";
            Push("10 census bag", output);
        }

        {
            MemberRow output = Blank("content", "", "0");
            output.Entity = "decision";
            output.BaseName = sources.BaseByEntity["decision"];
            output.Member = "Id";
            output.CsType = "string";
            output.Get = "hand";
            output.Set = "refuse";
            output.SetReason = "identity";
            output.Access = "hand";
            output.Status = "hand";
            output.Exemption = "compound";
            output.Locator = "0x14046BE80#L703-L705";
            output.GetWitness = sources.WitnessOf(0x14046be80, "decision identity").ToString();
            output.Note = "no id key exists for a decision: the block key is the identity, so Id and Name are the same value";
            Push("10 census identity", output);
        }

        {
            MemberRow output = Blank("content", "", "0");
            output.Entity = "decision";
            output.BaseName = sources.BaseByEntity["decision"];
            output.Member = "Section";
            output.CsType = "DecisionSection";
            output.Get = "hand";
            output.Set = "hand";
            output.Access = "hand";
            output.Status = "hand";
            output.Exemption = "compound";
            output.Locator = "0x14046BE80#L485-L616";
            output.GetWitness = sources.WitnessOf(0x14046be80, "decision section").ToString();
            output.Note = "the section key files a decision in one of the fourteen manager vector pairs and sets the object's own section byte; the member is the token the loader dispatches on, and the scoped registration (ABI 124) places the decision in that pair";
            Push("10 census section", output);
        }

        int seedsApplied = 0;
        foreach (Row seed in sources.Seeds)
        {
            string source = sources.Required(seed, "source");
            string script = sources.Required(seed, "script");
            List<MemberRow> matches = rows.Where(row => row.Source == source && row.Script == script).ToList();
            if (matches.Count != 1)
            {
                ImportBaseMembersSources.Fail("seeds.csv row " + seed.Line + ": " + source + "/" + script + " matches " + matches.Count + " rows, not one");
            }

            MemberRow row = matches[0];
            string entity = sources.Required(seed, "entity");
            row.Entity = entity;
            if (!sources.BaseByEntity.TryGetValue(entity, out string? baseName))
            {
                ImportBaseMembersSources.Fail("seeds.csv row " + seed.Line + ": entity '" + entity + "' has no bases.csv row");
            }

            row.BaseName = baseName;
            row.Member = sources.Required(seed, "member");
            row.CsType = sources.Required(seed, "cs_type");
            row.Path = sources.Required(seed, "path");
            row.Get = sources.Required(seed, "get");
            if (row.Get != "raw")
            {
                ImportBaseMembersSources.Fail("seeds.csv row " + seed.Line + ": a seed is a cited read, so get must be raw");
            }

            row.Set = sources.Required(seed, "set");
            row.SetReason = sources.Text(seed, "set_reason");
            row.Status = "proved";
            row.Access = "get+set";
            row.Exemption = "";
            row.SetWitness = "0";
            row.Locator = Regex.Replace(sources.Required(seed, "locator"), "^artifact:", "");
            row.GetWitness = sources.WitnessOf(sources.AddressOf(row.Locator)!.Value, "seed '" + script + "'").ToString();
            string seedNote = sources.Required(seed, "note");
            row.Note = row.Note == "" ? seedNote : row.Note + "; " + seedNote;
            seedsApplied += 1;
        }

        foreach (Row seed in sources.Seeds)
        {
            string path = sources.Required(seed, "path");
            if (!SeedPath.IsMatch(path))
            {
                ImportBaseMembersSources.Fail("seeds.csv row " + seed.Line + ": path '" + path + "' is not in the 3.4 grammar");
            }
        }

        {
            MemberRow output = Blank("runtime", "", "0");
            output.Entity = "character";
            output.BaseName = sources.BaseByEntity["character"];
            output.Member = "BaseFertility";
            output.CsType = "int";
            output.Path = "@0x28*@0x194:i32";
            output.Get = "raw";
            output.Set = "refuse";
            output.SetReason = "no-mutator";
            output.Access = "get+set";
            output.Status = "proved";
            output.Locator = "0x1401B9300#L1109";
            output.GetWitness = sources.WitnessOf(0x1401b9300, "base fertility").ToString();
            output.Note = "no base_fertility token exists and no trigger reads +0x194; the recompute reads it as the base of the effective +0x198, the record constructor initialises it to 500 (0x1401B2230#L81-L82), and the save prints it as fer (0x14022CC40#L418-L419)";
            Push("5 runtime engine-internal", output);
        }

        var titleHand = new[]
        {
            new[]
            {
                "Id", "int", "compound", "identity", "0x1409FDC40#L30-L57",
                "the pool slot index is the id: the record's +0x18 carries the slot under a generation byte, the create path storing (old & 0xff000000) + 0x1000000 | slot (0x1409FDC40#L30-L57); the walk is Title.Id's native entry, so a scalar path on the record cannot express it",
            },
            new[]
            {
                "Name", "string", "engine-string", "no-mutator", "title record+0x30 -> CTitle+0x10 std::string",
                "the name is the std::string at CTitle+0x10, reached through the record's +0x30 CTitle pointer (record+0x10 is the record's vtable); the bytes are Windows-1252 decoded to UTF-8, so a descriptor path cannot express it",
            },
            new[]
            {
                "Holder", "Character", "compound", "no-mutator",
                "0x140A61850#L1056-L1079; 0x140A64EF0#L297-L299",
                "the holder is the character pointer at CTitle+0x498: the title reader resolves the holder key (0x2743, token 10051) through the character table, tests +0x14 and +0x10 == 0x42, and stores the pointer (0x140A61850#L1056-L1079); the writer emits that character's id under the same key when the holder is alive (+0x1e9 & 2, 0x140A64EF0#L297-L299). It is a handle, not a scalar, so no path can express it and no script key mutates it",
            },
            new[]
            {
                "Province", "int", "compound", "no-mutator", "0x140B2BFC0#L63-L81",
                "the province id is the uint16 at CTitle+0x3e4, read only when the CTitle's +0x3f0 tier is 2 (county): the engine's own branch reads +0x3e0 for kind 1 and this word for kind 2, then indexes the world's province table with it (0x140B2BFC0#L63-L81). A record is followed to its +0x30 CTitle first, like Rank and Name, because a record's own +0x3e4 is not the title's province; a non-county title answers 0. The field is engine-owned and no script key sets it, so the setter refuses",
            },
        };
        foreach (string[] spec in titleHand)
        {
            MemberRow output = Blank("runtime", "", "0");
            output.Entity = "title";
            if (!sources.BaseByEntity.TryGetValue("title", out string? titleBase))
            {
                ImportBaseMembersSources.Fail("bases.csv: no row for entity title");
            }

            output.BaseName = titleBase;
            output.Member = spec[0];
            output.CsType = spec[1];
            output.Get = "hand";
            output.Set = "refuse";
            output.Access = "hand";
            output.Status = "hand";
            output.Exemption = spec[2];
            output.SetReason = spec[3];
            output.Locator = spec[4];
            output.Note = spec[5];
            Push("title identity", output);
        }

        {
            MemberRow output = Blank("runtime", "", "0");
            output.Entity = "title";
            if (!sources.BaseByEntity.TryGetValue("title", out string? titleBase))
            {
                ImportBaseMembersSources.Fail("bases.csv: no row for entity title");
            }

            output.BaseName = titleBase;
            output.Member = "Rank";
            output.CsType = "TitleRank";
            output.Get = "hand";
            output.Set = "refuse";
            output.SetReason = "no-mutator";
            output.Access = "hand";
            output.Status = "hand";
            output.Exemption = "compound";
            output.Locator = "0x140A453F0#L91-L92; 0x140A80170#L23-L51; 0x140A61850#L790-L805";
            output.GetWitness = sources.WitnessOf(0x140b2bfc0, "title rank").ToString();
            output.Note = "the tier is an int32 at CTitle+0x3f0, the object a title scope carries at +0x60 (the record reaches it at +0x30) and the field the engine's own rank arms read (1 barony, 2 county: 0x140B2BFC0#L63-L81); the ctor writes it from its tier argument (0x140A453F0#L91-L92) and the save loader derives it from the title key's letter (0x140A61850#L790-L805). A pool record carries no tier - its +0x3f0 answers 0 for all 7,483 records - so entry 21, which takes the scope's CTitle, and the census walk, which holds records and must read through +0x30, do not answer the same object for the same title. The capture answers 1 for every CTitle but cannot be read as a ladder or as a default: 4,421 of 4,863 CTitles carry a barony-only name (1 is correct for a barony), 383 carry a name that spans tiers (a higher title is named after its seat barony, held by the same character, so name and name+holder both fail) and none carries a name only a c_/d_/k_/e_ key uses, so no title in the pool is name-identifiable above barony and the tier is unmeasured; the field is engine-owned and no script key sets it, so the setter refuses";
            Push("title identity", output);
        }

        var instanceHand = new[]
        {
            new[]
            {
                "culture_instance", "CultureInstance", "Name", "string", "engine-string", "no-mutator",
                "0x140461F80#L39-L63",
                "the std::string at culture+0xc0, the field the ctor copies the key into (0x14045DD90#L52-L78) and the registry's finder compares; a culture has no ordinal, so this string is the whole identity",
            },
            new[]
            {
                "religion_instance", "ReligionInstance", "Id", "int", "compound", "identity",
                "0x140991270#L14-L17",
                "the registry ordinal at religion+0x100, assigned by the registration from the counter at registry+0x70 and turned back into the object by 0x1406E8990#L18-L27; the entry answers it only when the registry holds this same pointer at that index, which a scalar read of the field cannot check",
            },
            new[]
            {
                "religion_instance", "ReligionInstance", "Name", "string", "engine-string", "no-mutator",
                "0x140991880#L239-L265",
                "the std::string at religion+0x1e8 - the field the loader itself compares to find a religion, so it is the name a save writes and the root of the localisation keys",
            },
            new[]
            {
                "religion_instance", "ReligionInstance", "Group", "ReligionGroupInstance", "compound", "identity",
                "0x140ADF930#L23-L25",
                "the group object at religion+0x2f8, the pointer the religion_group trigger compares; the entry hands the object back as a handle, not the pointer as a number - a secret or true faith's group is its own (secret_religion_group, true_religion_group), so the group is read beside the faith and never derived from it",
            },
        };
        foreach (string[] spec in instanceHand)
        {
            MemberRow output = Blank("runtime", "", "0");
            output.Entity = spec[0];
            if (!sources.BaseByEntity.TryGetValue(spec[0], out string? baseName))
            {
                ImportBaseMembersSources.Fail("bases.csv: no row for entity " + spec[0]);
            }

            output.BaseName = baseName;
            output.Member = spec[2];
            output.CsType = spec[3];
            output.Get = "hand";
            output.Set = "refuse";
            output.Access = "hand";
            output.Status = "hand";
            output.Exemption = spec[4];
            output.SetReason = spec[5];
            output.Locator = spec[6];
            output.GetWitness = sources.WitnessOf(sources.AddressOf(spec[6])!.Value, "instance hand '" + spec[1] + "." + spec[2] + "'").ToString();
            output.Note = spec[7];
            Push("instance identity", output);
        }

        var derivedKeys = new HashSet<string>(
            rows.Select(row => row.Source + "#" + row.Entity + "#" + row.Script), StringComparer.Ordinal);
        foreach (Row overrideRow in sources.Overrides)
        {
            string overrideSource = sources.Text(overrideRow, "source");
            if (overrideSource != "manual" && overrideSource != "content")
            {
                continue;
            }

            if (overrideRow.Applied)
            {
                continue;
            }

            string entity = sources.Text(overrideRow, "entity");
            string script = sources.Text(overrideRow, "script");
            if (sources.Text(overrideRow, "member") == "")
            {
                continue;
            }

            if (derivedKeys.Contains(overrideSource + "#" + entity + "#" + script))
            {
                continue;
            }

            overrideRow.Applied = true;
            if (!sources.BaseByEntity.TryGetValue(entity, out string? baseName))
            {
                ImportBaseMembersSources.Fail("overrides.csv row " + overrideRow.Line + ": " + overrideSource + " entity '" + entity + "' has no bases.csv row");
            }

            string member = sources.Required(overrideRow, "member");
            string csType = sources.Required(overrideRow, "cs_type");
            string exemption = sources.Text(overrideRow, "exemption");
            string locator = sources.Required(overrideRow, "locator");
            if (sources.DecompTermOf(locator) == null)
            {
                ImportBaseMembersSources.Fail("overrides.csv row " + overrideRow.Line + ": locator '" + locator + "' is not a decomp body line");
            }

            MemberRow output = Blank(overrideSource, script, "0");
            output.Entity = entity;
            output.BaseName = baseName;
            output.Member = member;
            output.CsType = csType;
            if (sources.Text(overrideRow, "status") == "proved")
            {
                output.Get = "bag";
                output.Set = "bag";
                output.Access = "get+set";
                output.Status = "proved";
                output.Exemption = "";
                output.Path = sources.Text(overrideRow, "path");
            }
            else
            {
                output.Get = "hand";
                output.Set = sources.Text(overrideRow, "set") != "" ? sources.Text(overrideRow, "set") : "refuse";
                output.Access = "hand";
                output.Status = "hand";
                output.Exemption = exemption != "" ? exemption : "compound";
            }
            output.SetReason = sources.Text(overrideRow, "set_reason");
            output.Locator = locator;
            output.GetWitness = sources.WitnessOf(sources.AddressOf(locator)!.Value, "override '" + member + "'").ToString();
            output.Note = sources.Text(overrideRow, "note");
            Push(sources.Text(overrideRow, "status") == "proved" ? "manual content" : "manual hand", output);
        }

        int overridesApplied = 0;
        foreach (MemberRow row in rows)
        {
            Row? overrideRow = sources.OverrideByKey.TryGetValue(row.Source + "\0" + row.Entity + "\0" + row.Script, out Row? found) ? found : null;
            if (overrideRow != null && overrideRow.Applied)
            {
                continue;
            }

            if (overrideRow == null && row.Entity == "")
            {
                List<Row> candidates = (sources.OverrideByScript.TryGetValue(row.Source + "\0" + row.Script, out List<Row>? list) ? list : new List<Row>())
                    .Where(candidate => !candidate.Applied).ToList();
                if (candidates.Count > 1)
                {
                    ImportBaseMembersSources.Fail("overrides.csv: '" + row.Script + "' matches " + candidates.Count + " overrides and the row has no entity to pick one");
                }

                overrideRow = candidates.Count > 0 ? candidates[0] : null;
            }

            if (overrideRow == null)
            {
                continue;
            }

            overridesApplied += 1;
            overrideRow.Applied = true;
            string member = sources.Text(overrideRow, "member");
            string exemption = sources.Text(overrideRow, "exemption");
            string overrideNote = sources.Text(overrideRow, "note");
            string overrideEntity = sources.Text(overrideRow, "entity");
            if (overrideEntity == "-")
            {
                if (row.Entity != "")
                {
                    ImportBaseMembersSources.Fail("overrides.csv: " + row.Source + "/" + row.Script + " names no entity but the row derived '" + row.Entity + "'");
                }
            }
            else if (overrideEntity != "")
            {
                if (row.Entity != "" && row.Entity != overrideEntity)
                {
                    ImportBaseMembersSources.Fail("overrides.csv: " + row.Source + "/" + row.Script + " names entity '" + overrideEntity + "' but the row derived '" + row.Entity + "'");
                }

                row.Entity = overrideEntity;
                if (!sources.BaseByEntity.TryGetValue(overrideEntity, out string? baseName))
                {
                    ImportBaseMembersSources.Fail("overrides.csv: entity '" + overrideEntity + "' has no bases.csv row");
                }

                row.BaseName = baseName;
            }

            if (member != "")
            {
                row.Member = member;
            }

            if (sources.Text(overrideRow, "cs_type") != "")
            {
                row.CsType = sources.Text(overrideRow, "cs_type");
            }

            if (sources.Text(overrideRow, "set") != "")
            {
                row.Set = sources.Text(overrideRow, "set");
            }

            if (sources.Text(overrideRow, "set_witness") != "")
            {
                row.SetWitness = sources.Text(overrideRow, "set_witness");
            }

            if (exemption != "")
            {
                row.Exemption = exemption;
            }

            if (sources.Text(overrideRow, "set_reason") != "")
            {
                row.SetReason = sources.Text(overrideRow, "set_reason");
            }

            string censusNote = row.Note;
            if (overrideNote != "")
            {
                row.Note = row.Note == "" ? overrideNote : row.Note + "; " + overrideNote;
            }

            string overrideLocator = sources.Text(overrideRow, "locator");
            if (overrideLocator != "")
            {
                if (sources.DecompTermOf(overrideLocator) == null)
                {
                    ImportBaseMembersSources.Fail("overrides.csv row " + overrideRow.Line + ": locator '" + overrideLocator + "' is not a decomp body line");
                }

                row.Locator = overrideLocator;
            }

            if (row.Set == "refuse")
            {
                row.SetWitness = "0";
            }
            else if (sources.Text(overrideRow, "set") != "")
            {
                row.SetReason = "";
            }

            if (sources.Text(overrideRow, "status") == "proved")
            {
                string overridePath = sources.Text(overrideRow, "path");
                row.Status = "proved";
                row.Exemption = "";
                row.Get = "bag";
                row.Set = "bag";
                row.Access = "get+set";
                if (overridePath != "")
                {
                    row.Path = overridePath;
                }

                if (row.GetWitness == "0")
                {
                    row.GetWitness = sources.WitnessOf(sources.AddressOf(row.Locator)!.Value,
                        "override '" + row.Script + "'").ToString();
                }
            }

            if (sources.Text(overrideRow, "status") == "hand")
            {
                if (row.Status != "proved" && row.Status != "inferred" && row.Status != "exempt")
                {
                    ImportBaseMembersSources.Fail("overrides.csv row " + overrideRow.Line + ": status=hand needs a member row, this one is '" + row.Status + "'");
                }

                if (row.Set != "refuse" && row.Set != "hand")
                {
                    ImportBaseMembersSources.Fail("overrides.csv row " + overrideRow.Line + ": status=hand needs set=refuse or set=hand, the arm has '" + row.Set + "'");
                }

                row.Status = "hand";
                row.Access = "hand";
                row.Get = "hand";
                row.Path = "";
                row.Default = "";
                row.CsType = sources.Text(overrideRow, "cs_type");
                if (overrideNote != "")
                {
                    row.Note = censusNote == "" ? overrideNote : overrideNote + "; " + censusNote;
                }

                long? handAddress = sources.AddressOf(row.Locator);
                row.GetWitness = handAddress == null
                    ? "0"
                    : sources.WitnessOf(handAddress.Value, "override '" + row.Script + "'").ToString();
            }

            if (row.Status == "exempt" && member != "" && ImportBaseMembersSources.HandCodes.Contains(exemption))
            {
                if (row.Entity == "")
                {
                    ImportBaseMembersSources.Fail("overrides.csv: " + row.Script + " turns a row into a hand member but names no entity");
                }

                row.Status = "hand";
                row.Get = "hand";
                if (row.Set == "none")
                {
                    row.Set = "refuse";
                }

                row.Access = "hand";
                if (row.GetWitness == "0")
                {
                    row.GetWitness = sources.WitnessOf(sources.AddressOf(row.Locator)!.Value, "override '" + row.Script + "'").ToString();
                }
            }
        }

        foreach (Row overrideRow in sources.Overrides)
        {
            if (!overrideRow.Applied)
            {
                ImportBaseMembersSources.Fail("overrides.csv: no evidence row for " + sources.Text(overrideRow, "source") + "/" +
                                              sources.Text(overrideRow, "entity") + "/" + sources.Text(overrideRow, "script"));
            }
        }

        List<Row> sharedPaths = sources.ParseCsv(sources.SharedPathsPath, "ck2net/gen/base/shared-paths.csv");
        sources.RequireColumns(sharedPaths, new[]
        {
            "entity", "path", "script", "verdict", "alias", "fix_path", "fix_cs_type", "exemption", "note",
        }, "ck2net/gen/base/shared-paths.csv");
        var sharedVerdicts = new HashSet<string>(StringComparer.Ordinal) { "keep", "alias", "mask", "open", "error" };
        const string aliasValues = "^(canonical|mask|synonym:[A-Z][A-Za-z0-9_]*|open:[a-z0-9][a-z0-9.-]*)$";

        var preGroups = new Dictionary<string, List<MemberRow>>(StringComparer.Ordinal);
        foreach (MemberRow row in rows)
        {
            if (row.Source != "runtime" || row.Status == "exempt" || row.Path == "")
            {
                continue;
            }

            string key = row.Entity + "\0" + AddressOfPath(row.Path);
            if (!preGroups.TryGetValue(key, out List<MemberRow>? group))
            {
                group = new List<MemberRow>();
                preGroups[key] = group;
            }

            group.Add(row);
        }

        var duplicateRows = new HashSet<MemberRow>();
        foreach (List<MemberRow> group in preGroups.Values)
        {
            if (group.Count > 1)
            {
                foreach (MemberRow row in group)
                {
                    duplicateRows.Add(row);
                }
            }
        }

        var sharedByKey = new Dictionary<string, Row>(StringComparer.Ordinal);
        foreach (Row entry in sharedPaths)
        {
            string key = sources.Required(entry, "entity") + "\0" + sources.Required(entry, "script");
            if (sharedByKey.ContainsKey(key))
            {
                ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": duplicate " + key.Replace("\0", "/"));
            }

            sharedByKey[key] = entry;
        }

        foreach (MemberRow row in duplicateRows)
        {
            if (!sharedByKey.ContainsKey(row.Entity + "\0" + row.Script))
            {
                ImportBaseMembersSources.Fail("runtime member " + row.Entity + "." + row.Member + " shares an address and is not classified in shared-paths.csv");
            }
        }

        int sharedApplied = 0;
        foreach (Row entry in sharedPaths)
        {
            string entity = sources.Required(entry, "entity");
            string script = sources.Required(entry, "script");
            string verdict = sources.Required(entry, "verdict");
            if (!sharedVerdicts.Contains(verdict))
            {
                ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": verdict '" + verdict + "' is not keep, alias, mask, open or error");
            }

            List<MemberRow> matches = rows.Where(row => row.Source == "runtime" && row.Entity == entity && row.Script == script).ToList();
            if (matches.Count != 1)
            {
                ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": " + entity + "/" + script + " matches " + matches.Count + " runtime rows, not one");
            }

            MemberRow row = matches[0];
            string tablePath = sources.Text(entry, "path");
            if (tablePath != "" && row.Path != tablePath)
            {
                ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": " + entity + "/" + script + " has path '" + row.Path +
                    "', the table says '" + tablePath + "'");
            }

            string alias = sources.Text(entry, "alias");
            string fixPath = sources.Text(entry, "fix_path");
            string fixCs = sources.Text(entry, "fix_cs_type");
            string exemption = sources.Text(entry, "exemption");
            string entryNote = sources.Required(entry, "note");
            if (alias != "" && !Regex.IsMatch(alias, aliasValues))
            {
                ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": alias '" + alias + "' is not canonical, mask, synonym:<Member> or open:<ca" + "rd>");
            }

            if (verdict == "alias" || verdict == "open" || verdict == "mask")
            {
                if (alias == "")
                {
                    ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": verdict " + verdict + " needs an alias value");
                }

                row.Alias = alias;
            }

            if (verdict == "mask")
            {
                if (fixPath == "" || fixCs == "")
                {
                    ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": a mask row needs fix_path and fix_cs_type");
                }

                row.Path = fixPath;
                row.CsType = fixCs;
            }

            if (verdict == "keep" && (alias != "" || fixPath != "" || exemption != ""))
            {
                ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": keep carries no alias, fix_path or exemption");
            }

            if (verdict == "error")
            {
                if (exemption == "" && fixPath == "")
                {
                    ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": an error needs an exemption or a fix_path");
                }

                if (exemption != "")
                {
                    if (!ImportBaseMembersSources.NonMemberCodes.Contains(exemption))
                    {
                        ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": exemption '" + exemption + "' is not a non-member code");
                    }

                    if (fixPath != "")
                    {
                        ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": an exemption and a fix_path are two different fixes");
                    }

                    row.Status = "exempt";
                    row.Member = "";
                    row.CsType = "";
                    row.Path = "";
                    row.Default = "";
                    row.Get = "none";
                    row.Set = "none";
                    row.Access = "-";
                    row.Exemption = exemption;
                    row.SetReason = "";
                    row.GetWitness = "0";
                    row.SetWitness = "0";
                    row.Alias = "";
                }
                else
                {
                    if (fixCs == "")
                    {
                        ImportBaseMembersSources.Fail("shared-paths.csv row " + entry.Line + ": a fix_path needs fix_cs_type");
                    }

                    row.Path = fixPath;
                    row.CsType = fixCs;
                    row.Alias = "";
                }
            }

            row.Note = row.Note == "" ? entryNote : row.Note + "; " + entryNote;
            sharedApplied += 1;
        }

        foreach (KeylessRow pin in sources.KeylessRows)
        {
            bool present = rows.Any(row => row.Source == pin.Source && row.Entity == pin.Entity &&
                                           row.Script == "" && row.Member == pin.Member);
            if (!present)
            {
                ImportBaseMembersSources.Fail("the manifest has no " + pin.Source + "/" + pin.Entity + "/" + pin.Member + ": " + pin.Block + " was deleted or renamed");
            }
        }

        var seen = new HashSet<string>(StringComparer.Ordinal);
        foreach (MemberRow row in rows)
        {
            string where = row.Source + "/" + row.Script + " (" + row.Entity + ")";
            string key = row.Source + "\0" + row.Entity + "\0" +
                         (row.Script == "" ? "member:" + row.Member : row.Script);
            if (!seen.Add(key))
            {
                ImportBaseMembersSources.Fail("two rows for " + where);
            }

            if (row.Status == "exempt")
            {
                if (row.Member != "")
                {
                    ImportBaseMembersSources.Fail(where + ": an exempt row has a member");
                }

                if (row.Get != "none" || row.Set != "none" || row.Access != "-")
                {
                    ImportBaseMembersSources.Fail(where + ": an exempt row has an accessor");
                }

                if (!ImportBaseMembersSources.NonMemberCodes.Contains(row.Exemption))
                {
                    ImportBaseMembersSources.Fail(where + ": exemption '" + row.Exemption + "' is not a non-member code");
                }

                if (row.SetReason != "")
                {
                    ImportBaseMembersSources.Fail(where + ": an exempt row has a set_reason");
                }

                if (row.GetWitness != "0" || row.SetWitness != "0")
                {
                    ImportBaseMembersSources.Fail(where + ": an exempt row has a witness");
                }

                if (row.Locator == "")
                {
                    ImportBaseMembersSources.Fail(where + ": an exempt row has no locator");
                }

                continue;
            }

            if (row.Member == "")
            {
                ImportBaseMembersSources.Fail(where + ": a member row has no member name");
            }

            if (row.CsType == "" && row.Access != "hand")
            {
                ImportBaseMembersSources.Fail(where + ": a generated member has no cs_type; type it or exempt it with unknown-type");
            }

            if (!Regex.IsMatch(row.Member, "^[A-Z][A-Za-z0-9_]*$"))
            {
                ImportBaseMembersSources.Fail(where + ": member '" + row.Member + "' is not Pascal");
            }

            if (ImportBaseMembersSources.Keywords.Contains(row.Member))
            {
                ImportBaseMembersSources.Fail(where + ": member '" + row.Member + "' is a C# keyword");
            }

            if (ImportBaseMembersSources.Reserved.Contains(row.Member))
            {
                ImportBaseMembersSources.Fail(where + ": member '" + row.Member + "' is reserved");
            }

            if (row.Member == row.BaseName)
            {
                ImportBaseMembersSources.Fail(where + ": member equals its own Base name '" + row.BaseName + "'");
            }

            if (row.Locator == "")
            {
                ImportBaseMembersSources.Fail(where + ": a member row has no locator");
            }

            if (row.Get == "none")
            {
                ImportBaseMembersSources.Fail(where + ": a member row has no getter");
            }

            if (row.Set == "none")
            {
                ImportBaseMembersSources.Fail(where + ": a member row has no setter");
            }

            if ((row.GetWitness == "0" || row.GetWitness == "") && row.Access != "hand")
            {
                ImportBaseMembersSources.Fail(where + ": a generated member has no get witness");
            }

            if (row.Set == "refuse")
            {
                if (!ImportBaseMembersSources.SetReasons.Contains(row.SetReason))
                {
                    ImportBaseMembersSources.Fail(where + ": set=refuse needs a set_reason, has '" + row.SetReason + "'");
                }

                if (row.SetWitness != "0")
                {
                    ImportBaseMembersSources.Fail(where + ": set=refuse has a set witness");
                }
            }
            else if (row.Set == "do")
            {
                if (row.SetWitness != "0")
                {
                    ImportBaseMembersSources.Fail(where + ": set=do has a set witness");
                }

                if (row.SetReason != "")
                {
                    ImportBaseMembersSources.Fail(where + ": set=do carries the set_reason '" + row.SetReason + "'");
                }
            }
            else if (row.SetReason != "")
            {
                ImportBaseMembersSources.Fail(where + ": set=" + row.Set + " carries the set_reason '" + row.SetReason + "'");
            }

            if (row.Set == "raw" && row.SetWitness == "0")
            {
                ImportBaseMembersSources.Fail(where + ": set=raw needs a set witness");
            }

            if (row.Status == "hand")
            {
                if (row.Access != "hand")
                {
                    ImportBaseMembersSources.Fail(where + ": a hand row has access '" + row.Access + "'");
                }

                if (row.Exemption != "" && !ImportBaseMembersSources.HandCodes.Contains(row.Exemption))
                {
                    ImportBaseMembersSources.Fail(where + ": hand exemption '" + row.Exemption + "' is not a hand code");
                }
            }
            else if (row.Status == "proved" || row.Status == "inferred")
            {
                if (row.Access != "get+set")
                {
                    ImportBaseMembersSources.Fail(where + ": a generated row has access '" + row.Access + "'");
                }

                if (row.Exemption != "")
                {
                    ImportBaseMembersSources.Fail(where + ": a generated row carries the exemption '" + row.Exemption + "'");
                }
            }
            else
            {
                ImportBaseMembersSources.Fail(where + ": status '" + row.Status + "' is not in the closed set");
            }

            if (ImportBaseMembersSources.SetReasons.Contains(row.Exemption))
            {
                ImportBaseMembersSources.Fail(where + ": exemption holds the set-reason code '" + row.Exemption + "'");
            }

            foreach ((string column, string op) in new[] { ("get", row.Get), ("set", row.Set) })
            {
                Match call = Regex.Match(op, "^call:([0-9]+)$");
                if (!call.Success)
                {
                    continue;
                }

                long callId = long.Parse(call.Groups[1].Value);
                if (!sources.KnownIds.Contains(callId))
                {
                    ImportBaseMembersSources.Fail(where + ": " + column + "=" + op + " is not a CK2AL id");
                }

                if (column == "set" && row.SetWitness != call.Groups[1].Value)
                {
                    ImportBaseMembersSources.Fail(where + ": set=" + op + " must carry the same id in set_witness");
                }
            }

            if (row.GetWitness != "0" && !sources.KnownIds.Contains(long.Parse(row.GetWitness)))
            {
                ImportBaseMembersSources.Fail(where + ": get_witness " + row.GetWitness + " is not a CK2AL id");
            }

            if (row.SetWitness != "0" && !sources.KnownIds.Contains(long.Parse(row.SetWitness)))
            {
                ImportBaseMembersSources.Fail(where + ": set_witness " + row.SetWitness + " is not a CK2AL id");
            }
        }

        return new ImportRowsResult
        {
            CENSUS_ALIAS = censusAlias,
            CensusKinds = censusKinds,
            CensusRows = censusRows,
            Content = content,
            ContentSkipped = contentSkipped,
            KeptFieldRows = keptFieldRows,
            MergedKeys = mergedKeys,
            MergedRows = mergedRows,
            NamedNav = namedNav,
            NavKeys = navKeys,
            NavSwitches = navSwitches,
            NonDefinition = nonDefinition,
            OverridesApplied = overridesApplied,
            Rows = rows,
            Runtime = runtime,
            RuntimeEvidence = runtimeEvidence,
            SharedApplied = sharedApplied,
            SharedPaths = sharedPaths,
            StepCounts = stepCounts,
            UnnamedNav = unnamedNav,
        };
    }
}
