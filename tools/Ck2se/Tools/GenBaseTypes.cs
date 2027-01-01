using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.IO;
using System.Linq;
using System.Text;

namespace Ck2se.Tools;

public sealed class BaseTypesPaths
{
    public string Bases = "";
    public string Members = "";
    public string Enums = "";
    public string Modifiers = "";
    public string ContentEnums = "";
    public string Kinds = "";
    public string Census = "";
    public string Ck2al = "";
    public string Fields = "";
    public string? Dispatch;
    public string? NativeKeys;
}

public sealed class BaseTypesCounts
{
    public int Bases;
    public int Members;
    public int Exempt;
    public int Hand;
    public int Generated;
    public int Native;
    public int Effect;
    public int ModifierEntities;
    public int ModifierKeys;
    public int ModifierRows;
    public int ModifierProperties;
    public int ModifierNames;
    public int ModifierKindField;
}

public sealed class BaseTypesOutput
{
    public string Path = "";
    public string Text = "";
}

public sealed class BaseTypesResult
{
    public List<BaseInfo> Bases = new();
    public List<Member> NativeMembers = new();
    public BaseTypesCounts Counts = new();
    public List<BaseTypesOutput> Outputs = new();
    public Dictionary<string, string> Digests = new(StringComparer.Ordinal);
    public string ManifestDigest = "";
    public ModifierTable ModifierTable = new();
    public List<CensusRow> Rows = new();
}

public sealed class BaseTypesOptions
{
    public string? Root;
    public BaseTypesPaths? Paths;
    public string? ProvenanceCsOut;
    public string? ProvenanceHOut;
    public string? OutDir;
    public string? EnumsOut;
    public string? HeaderOut;
    public string? CppOut;
    public string? ModifierHeaderOut;
}

public sealed class BaseTypesWriteOptions
{
    public string? ApiDir;
    public string? NativeDir;
}

public sealed class BaseTypesCheckOptions
{
    public string? ApiDir;
}

public sealed class BaseTypesScaffoldOptions
{
    public string? OutDir;
}

public static class GenBaseTypes
{
    private static readonly Dictionary<string, string> ScopedKinds = new(StringComparer.Ordinal)
    {
        ["character"] = "Character",
        ["title"] = "Title",
        ["province"] = "Province",
        ["bloodline"] = "Bloodline",
    };

    [DoesNotReturn]
    private static void Fail(string message)
    {
        throw new ToolException(message);
    }

    public static BaseTypesPaths DefaultSources(string root)
    {
        string manifestDir = Path.Combine(root, "ck2net", "gen", "base");
        return new BaseTypesPaths
        {
            Bases = Path.Combine(manifestDir, "bases.csv"),
            Members = Path.Combine(manifestDir, "members.csv"),
            Enums = Path.Combine(manifestDir, "enums.csv"),
            Modifiers = Path.Combine(manifestDir, "modifier-keys.csv"),
            ContentEnums = Path.Combine(root, "ck2net", "gen", "enums.csv"),
            Kinds = Path.Combine(root, "ck2net", "gen", "kinds.csv"),
            Census = Path.Combine(root, "ck2net", "gen", "census", "events-decisions-2026-12-01.csv"),
            Ck2al = Path.Combine(root, "ck2al", "gen", "out", "ck2al-manifest.csv"),
            Dispatch = Path.Combine(root, "ck2net", "gen", "census", "key-dispatch.csv"),
            NativeKeys = Path.Combine(manifestDir, "native-keys.csv"),
            Fields = Path.Combine(root, "ck2net", "gen", "fields.csv"),
        };
    }

    private static string DefaultApiDir(string root)
    {
        return Path.Combine(root, "ck2net", "Api", "Entities");
    }

    private static string DefaultNativeDir(string root)
    {
        return Path.Combine(root, "ck2net", "Host", "native", "gen");
    }

    private static HashSet<string> SurfaceMembers(BaseInfo baseInfo)
    {
        var names = new HashSet<string>(StringComparer.Ordinal);
        if (baseInfo.Identity == "Name" || baseInfo.Identity == "Ordinal")
        {
            names.Add("Name");
        }

        if (baseInfo.Identity == "Ordinal")
        {
            names.Add("Ordinal");
        }

        if (baseInfo.LocTitle != "")
        {
            names.Add("Title");
        }

        if (baseInfo.LocDescription != "")
        {
            names.Add("Description");
        }

        return names;
    }

    public static BaseTypesResult Build(BaseTypesOptions? options = null)
    {
        options ??= new BaseTypesOptions();
        string root = options.Root ?? ToolCommon.FindRepoRoot();
        BaseTypesPaths paths = options.Paths ?? DefaultSources(root);
        if (paths.Modifiers == "")
        {
            Fail("build: no ck2net/gen/base/modifier-keys.csv path");
        }

        string basesText = GenBaseTypesModel.ReadText(paths.Bases);
        string membersText = GenBaseTypesModel.ReadText(paths.Members);
        string enumsText = GenBaseTypesModel.ReadText(paths.Enums);
        string modifiersText = GenBaseTypesModel.ReadText(paths.Modifiers);
        string dispatchText = paths.Dispatch == null ? "" : GenBaseTypesModel.ReadText(paths.Dispatch);
        string nativeKeysText = paths.NativeKeys == null ? "" : GenBaseTypesModel.ReadText(paths.NativeKeys);
        string fieldsText = paths.Fields == "" ? "" : GenBaseTypesModel.ReadText(paths.Fields);
        var digests = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            ["bases"] = ToolCommon.Sha256Hex(basesText),
            ["members"] = ToolCommon.Sha256Hex(membersText),
            ["enums"] = ToolCommon.Sha256Hex(enumsText),
            ["modifiers"] = ToolCommon.Sha256Hex(modifiersText),
            ["dispatch"] = ToolCommon.Sha256Hex(dispatchText),
            ["nativeKeys"] = ToolCommon.Sha256Hex(nativeKeysText),
            ["fields"] = ToolCommon.Sha256Hex(fieldsText),
        };
        string manifestDigest = ToolCommon.Sha256Hex(
            basesText + "\0" + membersText + "\0" + enumsText + "\0" + modifiersText + "\0" +
            dispatchText + "\0" + nativeKeysText + "\0" + fieldsText);

        List<Row> contentEnumRows = GenBaseTypesRules.ParseCsv(
            GenBaseTypesModel.ReadText(paths.ContentEnums), "ck2net/gen/enums.csv");
        var enumNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (Row row in contentEnumRows)
        {
            enumNames.Add(GenBaseTypesRules.Pascal(GenBaseTypesRules.RequireText(row, "enum")));
        }

        List<EnumGroup> baseEnums = GenBaseTypesModel.ParseEnums(enumsText, "ck2net/gen/base/enums.csv");
        var contentEnumNames = new HashSet<string>(enumNames, StringComparer.Ordinal);
        foreach (EnumGroup group in baseEnums)
        {
            string pascalName = GenBaseTypesRules.Pascal(group.Name);
            if (contentEnumNames.Contains(pascalName))
            {
                Fail("ck2net/gen/base/enums.csv: enum '" + group.Name + "' is already emitted by the gen-content command");
            }

            enumNames.Add(pascalName);
        }

        var context = new GenerationContext { Enums = enumNames, BaseNames = new HashSet<string>(StringComparer.Ordinal) };
        List<BaseInfo> bases = GenBaseTypesModel.ParseBases(basesText, context);
        string kindsPath = paths.Kinds == "" ? Path.Combine(root, "ck2net", "gen", "kinds.csv") : paths.Kinds;
        Dictionary<string, string> saveByBase = GenBaseTypesModel.ParseContentSaves(
            GenBaseTypesModel.ReadText(kindsPath), bases);
        HashSet<long> ck2alIds = GenBaseTypesModel.ReadCk2alIds(paths.Ck2al);
        FieldUnits units = GenBaseTypesModel.ParseFieldUnits(fieldsText);
        ParsedMembers parsed = GenBaseTypesModel.ParseMembers(membersText, bases, context, ck2alIds, units);
        Dictionary<string, string> arms = paths.Dispatch == null
            ? new Dictionary<string, string>(StringComparer.Ordinal)
            : GenBaseTypesModel.ParseDispatchArms(paths.Dispatch);
        Dictionary<string, NativeKeyShape> shapes = paths.NativeKeys == null
            ? new Dictionary<string, NativeKeyShape>(StringComparer.Ordinal)
            : GenBaseTypesModel.ParseNativeKeyShapes(paths.NativeKeys);
        int effectSetters = GenBaseTypesModel.ApplyEffectSetters(parsed.Members, arms, shapes);
        var counts = new BaseTypesCounts
        {
            Bases = bases.Count,
            Members = parsed.Members.Count + parsed.Exempt,
            Exempt = parsed.Exempt,
            Hand = parsed.Hand,
            Generated = parsed.Generated,
            Native = 0,
            Effect = effectSetters,
        };

        foreach (BaseInfo baseInfo in bases)
        {
            if (saveByBase.TryGetValue(baseInfo.Entity, out string? pilotSave) && pilotSave != baseInfo.Save)
            {
                Fail(baseInfo.Base + ": ck2net/gen/kinds.csv save '" + pilotSave + "' disagrees with the bases.csv save '" +
                     (baseInfo.Save == "" ? "empty" : baseInfo.Save) + "'");
            }

            baseInfo.Members = parsed.Members.Where(member => member.BaseName == baseInfo.Base).ToList();
            baseInfo.Hand = baseInfo.Members.Where(member => member.Access == "hand").ToList();
            baseInfo.HandCount = baseInfo.Hand.Count;
            baseInfo.Members = baseInfo.Members.OrderBy(member => member.Name, StringComparer.Ordinal).ToList();
            if (baseInfo.Identity == "Id")
            {
                if (baseInfo.Shape != "handle-struct")
                {
                    Fail(baseInfo.Base + ": identity Id is a runtime id, so it needs handle-struct; " + GenBaseTypesModel.SplitRule(baseInfo.Base));
                }

                Member? idMember = baseInfo.Members.FirstOrDefault(member => member.Name == "Id");
                if (idMember == null)
                {
                    Fail(baseInfo.Base + ": identity Id needs an Id member in members.csv (the seeded runtime id)");
                }

                if (idMember.CsType != baseInfo.IdentityType)
                {
                    Fail(baseInfo.Base + ": identity Id is " + baseInfo.IdentityType + ", but the Id member is " + idMember.CsType);
                }
            }
            else if (baseInfo.Identity != "" && baseInfo.Shape != "definition-class")
            {
                Fail(baseInfo.Base + ": identity " + baseInfo.Identity + " is a definition identity, so it needs definition-class; " +
                     GenBaseTypesModel.SplitRule(baseInfo.Base));
            }

            if (baseInfo.Shape == "definition-class")
            {
                HashSet<string> surface = SurfaceMembers(baseInfo);
                foreach (Member member in baseInfo.Members)
                {
                    if (surface.Contains(member.Name))
                    {
                        Fail(GenBaseTypesRules.MemberLabel(member) + ": '" + member.Name + "' collides with the identity surface of " + baseInfo.Base);
                    }
                }

                if (GenBaseTypesModel.OrdinalSave(baseInfo) && baseInfo.Members.Any(member => member.Name == "Order"))
                {
                    Member order = baseInfo.Members.First(member => member.Name == "Order");
                    Fail(GenBaseTypesRules.MemberLabel(order) + ": 'Order' is generated from the '" + baseInfo.Save + "' save form of " +
                         baseInfo.Entity + "; a member row cannot also declare it");
                }
            }

            var names = new HashSet<string>(StringComparer.Ordinal);
            foreach (Member member in baseInfo.Members)
            {
                if (!names.Add(member.Name))
                {
                    Fail(baseInfo.Base + ": duplicate generated member '" + member.Name + "'");
                }

                foreach (string generated in new[] { "TrySet" + member.Name, "Try" + member.Name })
                {
                    if (names.Contains(generated))
                    {
                        Fail(baseInfo.Base + ": generated helper '" + generated + "' collides with a member");
                    }
                }

                member.Enums = context.Enums;
                member.BaseNames = context.BaseNames;
            }

            baseInfo.Hand = baseInfo.Hand.OrderBy(member => member.Name, StringComparer.Ordinal).ToList();
            bool hasContent = baseInfo.Members.Any(member => member.Access != "hand" && member.Get.Kind == "bag");
            bool hasRuntime = baseInfo.Members.Any(member => member.Access != "hand" && member.Get.Kind != "bag");
            if (hasContent && hasRuntime)
            {
                Fail(baseInfo.Base + ": one Base is one backend; " + GenBaseTypesModel.SplitRule(baseInfo.Base));
            }

            if (hasContent && baseInfo.Shape != "definition-class")
            {
                Fail(baseInfo.Base + ": content members require definition-class; " + GenBaseTypesModel.SplitRule(baseInfo.Base));
            }

            if (hasRuntime && baseInfo.Shape != "handle-struct")
            {
                Fail(baseInfo.Base + ": runtime members require handle-struct; " + GenBaseTypesModel.SplitRule(baseInfo.Base));
            }

            if (baseInfo.Shape != "handle-struct" && baseInfo.Members.Any(member => member.Native))
            {
                Fail(baseInfo.Base + ": a native row requires a handle Base; " + GenBaseTypesModel.SplitRule(baseInfo.Base));
            }
        }

        ModifierTable modifierTable = GenBaseTypesModel.ParseModifiers(modifiersText, bases, parsed.Members);
        foreach (BaseInfo baseInfo in bases)
        {
            baseInfo.Modifiers = modifierTable.ByEntity.TryGetValue(baseInfo.Entity, out BaseInfo? value) ? value : null;
        }

        counts.ModifierEntities = modifierTable.ByEntity.Count;
        counts.ModifierKeys = modifierTable.KeysPerKind;
        counts.ModifierRows = modifierTable.Counts["rows"];
        counts.ModifierProperties = modifierTable.Properties.Count;
        counts.ModifierNames = modifierTable.KeysPerKind - modifierTable.Properties.Count;
        counts.ModifierKindField = modifierTable.Counts["kind-field"];

        var nativeMembers = new List<Member>();
        foreach (BaseInfo baseInfo in bases)
        {
            foreach (Member member in baseInfo.Members)
            {
                if (!member.Native)
                {
                    continue;
                }

                if (baseInfo.Shape != "handle-struct")
                {
                    Fail(GenBaseTypesRules.MemberLabel(member) + ": a native row requires handle-struct; " + GenBaseTypesModel.SplitRule(baseInfo.Base));
                }

                bool getNative = member.Get.Kind == "raw" || member.Get.Kind == "call";
                bool setNative = member.Set.Kind == "raw" || member.Set.Kind == "call";
                if (!getNative && !setNative)
                {
                    Fail(GenBaseTypesRules.MemberLabel(member) + ": native row with no native op");
                }

                if (member.Path == null && member.Get.Kind != "call")
                {
                    Fail(GenBaseTypesRules.MemberLabel(member) + ": a native getter needs a path or get=call");
                }

                nativeMembers.Add(member);
            }
        }

        nativeMembers = nativeMembers.OrderBy(member => member.Base.EntityId)
            .ThenBy(member => member.Name, StringComparer.Ordinal).ToList();
        for (int index = 0; index < nativeMembers.Count; index += 1)
        {
            nativeMembers[index].Index = index;
        }

        counts.Native = nativeMembers.Count;

        string defaultApiDir = DefaultApiDir(root);
        string apiDir = options.OutDir ?? defaultApiDir;
        string nativeDir = DefaultNativeDir(root);
        var outputs = new List<BaseTypesOutput>
        {
            new()
            {
                Path = options.ProvenanceCsOut ?? Path.Combine(defaultApiDir, "Provenance.g.cs"),
                Text = GenBaseTypesRender.ProvenanceBody("//", counts, digests, manifestDigest),
            },
            new()
            {
                Path = options.ProvenanceHOut ?? Path.Combine(nativeDir, "ck2net_provenance.g.h"),
                Text = GenBaseTypesRender.ProvenanceBody("//", counts, digests, manifestDigest),
            },
        };
        foreach (BaseInfo baseInfo in bases)
        {
            outputs.Add(new BaseTypesOutput
            {
                Path = Path.Combine(apiDir, baseInfo.Base + ".g.cs"),
                Text = GenBaseTypesRender.CsBase(baseInfo, context, counts),
            });
        }

        if (modifierTable.Properties.Count > 0)
        {
            outputs.Add(new BaseTypesOutput
            {
                Path = Path.Combine(apiDir, "ModifierBlock.g.cs"),
                Text = GenBaseTypesRender.CsModifierBlock(modifierTable),
            });
            outputs.Add(new BaseTypesOutput
            {
                Path = Path.Combine(apiDir, "DynamicModifierBlock.g.cs"),
                Text = GenBaseTypesRender.CsDynamicModifierBlock(modifierTable),
            });
        }

        outputs.Add(new BaseTypesOutput
        {
            Path = options.EnumsOut ?? Path.Combine(defaultApiDir, "Enums.g.cs"),
            Text = GenBaseTypesRender.EnumsCs(baseEnums),
        });
        outputs.Add(new BaseTypesOutput
        {
            Path = options.HeaderOut ?? Path.Combine(nativeDir, "ck2net_base_table.g.h"),
            Text = GenBaseTypesRender.NativeTableH(bases, nativeMembers, parsed.Members.Count),
        });
        outputs.Add(new BaseTypesOutput
        {
            Path = options.CppOut ?? Path.Combine(nativeDir, "ck2net_base_table.g.cpp"),
            Text = GenBaseTypesRender.NativeTableCpp(),
        });
        outputs.Add(new BaseTypesOutput
        {
            Path = options.ModifierHeaderOut ?? Path.Combine(nativeDir, "ck2net_modifier_table.g.h"),
            Text = GenBaseTypesRender.ModifierTableH(modifierTable),
        });

        var rows = new List<CensusRow>();
        foreach (Member member in parsed.Members)
        {
            rows.Add(new CensusRow(member.Entity, member.Script));
        }

        foreach (ExemptRow exemptRow in parsed.ExemptRows)
        {
            rows.Add(new CensusRow(exemptRow.Entity, exemptRow.Script));
        }

        return new BaseTypesResult
        {
            Bases = bases,
            NativeMembers = nativeMembers,
            Counts = counts,
            Outputs = outputs,
            Digests = digests,
            ManifestDigest = manifestDigest,
            ModifierTable = modifierTable,
            Rows = rows,
        };
    }

    public static List<BaseTypesOutput> WriteOutputs(BaseTypesResult result, BaseTypesWriteOptions? options = null)
    {
        options ??= new BaseTypesWriteOptions();
        string root = ToolCommon.FindRepoRoot();
        string apiDir = options.ApiDir ?? DefaultApiDir(root);
        string nativeDir = options.NativeDir ?? DefaultNativeDir(root);
        string[] roots = { Path.GetFullPath(apiDir), Path.GetFullPath(nativeDir) };
        char separator = Path.DirectorySeparatorChar;
        foreach (BaseTypesOutput output in result.Outputs)
        {
            string path = Path.GetFullPath(output.Path);
            bool inside = roots.Any(item => path == item || path.StartsWith(item + separator, StringComparison.Ordinal));
            if (!inside)
            {
                Fail("writeOutputs: " + output.Path + " is outside " + string.Join(" and ", roots) +
                     "; pass every output path for this run");
            }
        }

        Directory.CreateDirectory(apiDir);
        Directory.CreateDirectory(nativeDir);
        var expected = new HashSet<string>(result.Outputs.Select(output => Path.GetFullPath(output.Path)), StringComparer.Ordinal);
        if (Directory.Exists(apiDir))
        {
            foreach (string entry in Directory.GetFileSystemEntries(apiDir))
            {
                string name = Path.GetFileName(entry);
                if (!name.EndsWith(".g.cs", StringComparison.Ordinal))
                {
                    continue;
                }

                string path = Path.GetFullPath(entry);
                if (!expected.Contains(path))
                {
                    File.Delete(path);
                }
            }
        }

        foreach (BaseTypesOutput output in result.Outputs)
        {
            ToolCommon.WriteText(output.Path, output.Text);
        }

        return result.Outputs;
    }

    public static List<string> CheckOutputs(BaseTypesResult result, BaseTypesCheckOptions? options = null)
    {
        options ??= new BaseTypesCheckOptions();
        string root = ToolCommon.FindRepoRoot();
        string apiDir = options.ApiDir ?? DefaultApiDir(root);
        var failures = new List<string>();
        foreach (BaseTypesOutput output in result.Outputs)
        {
            string committed;
            try
            {
                committed = ToolCommon.ReadText(output.Path);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                failures.Add("missing " + output.Path + "; run: " + ToolCommon.CommandLine("gen-base-types"));
                continue;
            }

            if (committed != output.Text)
            {
                failures.Add(output.Path + " does not match the manifest; run: " + ToolCommon.CommandLine("gen-base-types"));
            }
        }

        var expected = new HashSet<string>(result.Outputs.Select(output => Path.GetFullPath(output.Path)), StringComparer.Ordinal);
        if (Directory.Exists(apiDir))
        {
            foreach (string entry in Directory.GetFileSystemEntries(apiDir))
            {
                string name = Path.GetFileName(entry);
                if (!name.EndsWith(".g.cs", StringComparison.Ordinal))
                {
                    continue;
                }

                string path = Path.GetFullPath(entry);
                if (!expected.Contains(path))
                {
                    failures.Add("orphan " + path + " has no row in bases.csv; run: " + ToolCommon.CommandLine("gen-base-types"));
                }
            }
        }

        foreach (BaseInfo baseInfo in result.Bases)
        {
            string path = Path.Combine(apiDir, baseInfo.Base + ".cs");
            if (!File.Exists(path))
            {
                failures.Add("missing hand partial " + path + "; run: " + ToolCommon.CommandLine("gen-base-types") + " --scaffold");
            }
        }

        if (result.ModifierTable != null && result.ModifierTable.Properties.Count > 0)
        {
            string path = Path.Combine(apiDir, "ModifierBlock.cs");
            if (!File.Exists(path))
            {
                failures.Add("missing hand partial " + path + " (the modifier block's bag and string accessor)");
            }
        }

        return failures;
    }

    private static string ScaffoldBase(BaseInfo baseInfo)
    {
        var lines = new List<string>
        {
            "// Hand-written part of " + baseInfo.Base + ". The generated part is " + baseInfo.Base + ".g.cs.",
            "// Created once by: " + ToolCommon.CommandLine("gen-base-types") + " --scaffold. Edit it freely; the",
            "// generator never overwrites it.",
            "",
            "using System;",
        };
        if (baseInfo.Shape == "definition-class")
        {
            lines.Add("using Ck2Net.Api.Content;");
        }

        lines.Add("");
        lines.Add("namespace Ck2Net.Api");
        lines.Add("{");
        if (baseInfo.Shape == "handle-struct")
        {
            if (!ScopedKinds.TryGetValue(baseInfo.Entity, out string? kind))
            {
                Fail(baseInfo.Base + ": a handle-struct row needs a ScopeKind in SCOPED_KINDS");
            }

            lines.Add("    /// <summary>");
            lines.Add("    /// The hand part of " + baseInfo.Base + ": the payload and the internal seam. Generated");
            lines.Add("    /// members live in " + baseInfo.Base + ".g.cs.");
            lines.Add("    /// </summary>");
            lines.Add("    public readonly partial struct " + baseInfo.Base);
            lines.Add("    {");
            lines.Add("        private readonly Scope _scope;");
            lines.Add("");
            lines.Add("        internal " + baseInfo.Base + "(Scope scope)");
            lines.Add("        {");
            lines.Add("            if (scope.Kind != ScopeKind." + kind + ")");
            lines.Add("                throw new ArgumentException(\"a " + baseInfo.Base + " handle requires a " + kind + " scope\", nameof(scope));");
            lines.Add("            _scope = scope;");
            lines.Add("        }");
            lines.Add("");
            lines.Add("        internal nint RawPointer => _scope.RawPointer;");
            lines.Add("");
            lines.Add("        internal int RawId => _scope.RawId;");
            lines.Add("");
            lines.Add("        internal const int kHandMembers = " + baseInfo.HandCount + ";");
        }
        else
        {
            lines.Add("    /// <summary>");
            lines.Add("    /// The hand part of " + baseInfo.Base + ": the kind constructor and any definition");
            lines.Add("    /// relationship. Generated bag members live in " + baseInfo.Base + ".g.cs.");
            lines.Add("    /// </summary>");
            lines.Add("    public sealed partial class " + baseInfo.Base);
            lines.Add("    {");
            lines.Add("        public " + baseInfo.Base + "()");
            lines.Add("            : base(" + GenBaseTypesRules.Quote(baseInfo.Entity) + ")");
            lines.Add("        {");
            lines.Add("        }");
            lines.Add("");
            lines.Add("        internal const int kHandMembers = " + baseInfo.HandCount + ";");
        }

        lines.Add("    }");
        lines.Add("}");
        lines.Add("");
        return string.Join("\n", lines);
    }

    public static List<string> ScaffoldMissing(BaseTypesResult result, BaseTypesScaffoldOptions? options = null)
    {
        options ??= new BaseTypesScaffoldOptions();
        string root = ToolCommon.FindRepoRoot();
        string dir = options.OutDir ?? DefaultApiDir(root);
        Directory.CreateDirectory(dir);
        var created = new List<string>();
        foreach (BaseInfo baseInfo in result.Bases)
        {
            string path = Path.Combine(dir, baseInfo.Base + ".cs");
            if (File.Exists(path))
            {
                continue;
            }

            ToolCommon.WriteText(path, ScaffoldBase(baseInfo));
            created.Add(path);
        }

        return created;
    }

    public static int Run(string root, string[] flags)
    {
        bool check = flags.Contains("--check");
        bool scaffold = flags.Contains("--scaffold");
        bool coverage = flags.Contains("--coverage");
        BaseTypesResult result = Build(new BaseTypesOptions { Root = root });

        if (scaffold)
        {
            List<string> created = ScaffoldMissing(result, new BaseTypesScaffoldOptions { OutDir = DefaultApiDir(root) });
            if (created.Count == 0)
            {
                Console.WriteLine("every hand partial already exists; nothing scaffolded");
            }
            else
            {
                foreach (string path in created)
                {
                    Console.WriteLine("created " + path);
                }
            }

            return 0;
        }

        if (check)
        {
            List<string> failures = CheckOutputs(result, new BaseTypesCheckOptions { ApiDir = DefaultApiDir(root) });
            foreach (string failure in failures)
            {
                Console.Error.WriteLine(failure);
            }

            if (failures.Count > 0)
            {
                return 1;
            }

            Console.WriteLine("generated base types match the manifest (" + result.Bases.Count + " bases, " +
                              result.Counts.Members + " member rows, " + result.Counts.Native + " native rows, " +
                              result.Counts.ModifierRows + " modifier key rows over " + result.Counts.ModifierEntities + " kinds; " +
                              result.Counts.Effect + " set=do writer-unproved placeholders)");
            if (coverage)
            {
                string census = Path.Combine(root, "ck2net", "gen", "census", "events-decisions-2026-12-01.csv");
                if (!File.Exists(census))
                {
                    Console.Error.WriteLine("missing " + census + ": the census gate has no corpus");
                    return 1;
                }

                CensusCoverageResult report = GenBaseTypesModel.CensusCoverage(
                    ToolCommon.ReadText(census), result.Rows);
                if (report.Uncovered.Count > 0)
                {
                    foreach (string key in report.Uncovered)
                    {
                        Console.Error.WriteLine("uncovered census key " + key);
                    }

                    return 1;
                }

                Console.WriteLine("census coverage: " + report.Keys + " event/decision keys, 0 uncovered");
            }

            return 0;
        }

        WriteOutputs(result, new BaseTypesWriteOptions
        {
            ApiDir = DefaultApiDir(root),
            NativeDir = DefaultNativeDir(root),
        });
        foreach (BaseTypesOutput output in result.Outputs)
        {
            Console.WriteLine("wrote " + output.Path);
        }

        return 0;
    }
}
