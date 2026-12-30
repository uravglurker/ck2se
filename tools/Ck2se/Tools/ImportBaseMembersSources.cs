using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public sealed class ContentType
{
    public string Cs = "";
    public string? Terminal;
    public int? Width;
}

public sealed class KeylessRow
{
    public string Source = "";
    public string Entity = "";
    public string Member = "";
    public string Block = "";
}

public sealed class ImportBaseMembersSources
{
    public readonly string Root;
    public readonly string RuntimePath;
    public readonly string ContentPath;
    public readonly string ContentKindsPath;
    public readonly string NavPath;
    public readonly string BasesPath;
    public readonly string OverridesPath;
    public readonly string ModifierKindsPath;
    public readonly string SharedPathsPath;
    public readonly string SeedsPath;
    public readonly string EnumsPath;
    public readonly string ContentEnumsPath;
    public readonly string FieldsPath;
    public readonly string ManifestPath;
    public readonly string ModifiersPath;
    public readonly string CensusPath;
    public readonly string ManifestLabel;
    public readonly string OutPath;
    public readonly string OutModifiersPath;

    public static readonly string[] Columns =
    {
        "entity", "base", "member", "script", "token_id", "source", "cs_type", "default",
        "path", "get", "set", "access", "status", "get_witness", "set_witness", "locator",
        "exemption", "set_reason", "note", "alias",
    };

    public static readonly HashSet<string> HandCodes = new(StringComparer.Ordinal)
    {
        "scope-link", "engine-string", "container", "compound",
    };

    public static readonly HashSet<string> NonMemberCodes = new(StringComparer.Ordinal)
    {
        "predicate", "command", "collection", "no-slot", "unattributed", "ambiguous", "not-a-field",
        "unknown-type", "identity-surface",
        "deferred",
        "block-field",
    };

    public static readonly HashSet<string> SetReasons = new(StringComparer.Ordinal)
    {
        "write-none", "no-mutator", "identity", "derived",
    };

    public static readonly HashSet<string> Reserved = new(StringComparer.Ordinal)
    {
        "RawPointer", "Base", "Scope", "Pointer", "Equals", "GetHashCode", "ToString", "GetType",
        "MemberwiseClone", "Finalize",
    };

    public static readonly HashSet<string> Keywords = new(
        ("abstract as base bool break byte case catch char checked class const continue decimal default " +
         "delegate do double else enum event explicit extern false finally fixed float for foreach goto if implicit in " +
         "int interface internal is lock long namespace new null object operator out override params private protected " +
         "public readonly ref return sbyte sealed short sizeof stackalloc static string struct switch this throw true " +
         "try typeof uint ulong unchecked unsafe ushort using virtual void volatile while").Split(' '),
        StringComparer.Ordinal);

    public static readonly Dictionary<string, string> NavTarget = new(StringComparer.Ordinal)
    {
        ["character"] = "Character",
        ["title"] = "Title",
        ["province"] = "Province",
        ["bloodline"] = "BloodlineInstance",
        ["context"] = "Character",
    };

    private sealed class RuntimeTerminal
    {
        public string Terminal = "";
        public int Width;
    }

    private static readonly Dictionary<string, RuntimeTerminal> RuntimeTerminals = new(StringComparer.Ordinal)
    {
        ["sbyte"] = new() { Terminal = "i8", Width = 1 },
        ["byte"] = new() { Terminal = "u8", Width = 1 },
        ["bool"] = new() { Terminal = "u8", Width = 1 },
        ["short"] = new() { Terminal = "i16", Width = 2 },
        ["ushort"] = new() { Terminal = "u16", Width = 2 },
        ["int"] = new() { Terminal = "i32", Width = 4 },
        ["uint"] = new() { Terminal = "u32", Width = 4 },
        ["long"] = new() { Terminal = "i64", Width = 8 },
        ["ulong"] = new() { Terminal = "u64", Width = 8 },
        ["float"] = new() { Terminal = "f32", Width = 4 },
    };

    public static readonly Dictionary<string, ContentType> ContentTypes = new(StringComparer.Ordinal)
    {
        ["bool"] = new() { Cs = "bool", Terminal = "u8", Width = 1 },
        ["int"] = new() { Cs = "int", Terminal = "i32", Width = 4 },
        ["byte"] = new() { Cs = "byte", Terminal = "u8", Width = 1 },
        ["uint"] = new() { Cs = "uint", Terminal = "u32", Width = 4 },
        ["longlong"] = new() { Cs = "long", Terminal = "i64", Width = 8 },
        ["int64"] = new() { Cs = "long", Terminal = "i64", Width = 8 },
        ["ulonglong"] = new() { Cs = "ulong", Terminal = "u64", Width = 8 },
        ["undefined1"] = new() { Cs = "byte", Terminal = "u8", Width = 1 },
        ["undefined4"] = new() { Cs = "uint", Terminal = "u32", Width = 4 },
        ["undefined8"] = new() { Cs = "ulong", Terminal = "u64", Width = 8 },
        ["string"] = new() { Cs = "string" },
        ["string-list"] = new() { Cs = "IList<string>" },
        ["string-vector"] = new() { Cs = "IList<string>" },
        ["vector<int>"] = new() { Cs = "IList<int>" },
        ["vector"] = new() { Cs = "" },
        ["embedded-clause"] = new() { Cs = "" },
        ["field-group"] = new() { Cs = "" },
        ["unknown"] = new() { Cs = "" },
        [""] = new() { Cs = "" },
    };

    public readonly List<Row> Bases;
    public readonly Dictionary<string, string> BaseByEntity = new(StringComparer.Ordinal);
    public readonly Dictionary<string, string> IdentityByEntity = new(StringComparer.Ordinal);
    public readonly Dictionary<string, string> ShapeByEntity = new(StringComparer.Ordinal);
    public readonly Dictionary<string, string> EntityByContentKind = new(StringComparer.Ordinal);
    public readonly List<Row> Overrides;
    public readonly List<Row> ModifierKinds;
    public readonly Dictionary<string, Row> OverrideByKey = new(StringComparer.Ordinal);
    public readonly Dictionary<string, List<Row>> OverrideByScript = new(StringComparer.Ordinal);
    public readonly List<Row> Seeds;
    public readonly HashSet<string> EnumOwned = new(StringComparer.Ordinal);
    public readonly List<Row> ContentKinds;
    public readonly Dictionary<string, long?> CtorByKind = new(StringComparer.Ordinal);
    public readonly Dictionary<string, string> HandlerByKind = new(StringComparer.Ordinal);
    public readonly Dictionary<string, HashSet<string>> HandlersByKind = new(StringComparer.Ordinal);
    public readonly List<Row> Fields;
    private readonly Dictionary<string, string> _defaultByKindScript = new(StringComparer.Ordinal);
    private readonly Dictionary<string, string> _ctorDefaults = new(StringComparer.Ordinal)
    {
        ["buildings\0holding_type"] = "0",
        ["job_titles\0attribute"] = "5",
        ["job_titles\0show_in_council_screen"] = "1",
        ["job_actions\0attribute"] = "2",
        ["job_actions\0attribute_cap"] = "2147483647",
        ["council_positions\0icon"] = "1",
        ["council_positions\0may_request_law_change"] = "1",
        ["traits\0attribute"] = "0",
        ["traits\0combat"] = "5",
        ["traits\0can_hold_titles"] = "1",
        ["traits\0customizer"] = "1",
    };

    public readonly List<Row> Manifest;
    private readonly Dictionary<long, long> _idByAddress = new();
    public readonly HashSet<long> KnownIds;
    public readonly HashSet<string> AddressesWithoutId = new(StringComparer.Ordinal);

    public readonly List<KeylessRow> KeylessRows = new()
    {
        new() { Source = "runtime", Entity = "title", Member = "Id", Block = "the TITLE_HAND block" },
        new() { Source = "runtime", Entity = "title", Member = "Name", Block = "the TITLE_HAND block" },
        new() { Source = "runtime", Entity = "title", Member = "Holder", Block = "the TITLE_HAND block" },
        new() { Source = "runtime", Entity = "title", Member = "Rank", Block = "the title-tier block" },
        new() { Source = "runtime", Entity = "title", Member = "Province", Block = "the TITLE_HAND block" },
        new() { Source = "runtime", Entity = "culture_instance", Member = "Name", Block = "the INSTANCE_HAND block" },
        new() { Source = "runtime", Entity = "religion_instance", Member = "Id", Block = "the INSTANCE_HAND block" },
        new() { Source = "runtime", Entity = "religion_instance", Member = "Name", Block = "the INSTANCE_HAND block" },
        new() { Source = "runtime", Entity = "religion_instance", Member = "Group", Block = "the INSTANCE_HAND block" },
        new() { Source = "runtime", Entity = "character", Member = "BaseFertility", Block = "the base-fertility block" },
    };

    [DoesNotReturn]
    public static void Fail(string message)
    {
        throw new ToolException("import-base-members: " + message);
    }

    public ImportBaseMembersSources(string root)
    {
        Root = root;
        RuntimePath = Path.Combine(root, "ck2net", "gen", "census", "runtime-members-2026-11-30.csv");
        ContentPath = Path.Combine(root, "ck2net", "gen", "census", "content-fields-2026-11-30.csv");
        ContentKindsPath = Path.Combine(root, "ck2net", "gen", "census", "content-kinds-2026-11-30.csv");
        NavPath = Path.Combine(root, "ck2net", "gen", "census", "scope-links-2026-11-30.csv");
        BasesPath = Path.Combine(root, "ck2net", "gen", "base", "bases.csv");
        OverridesPath = Path.Combine(root, "ck2net", "gen", "base", "overrides.csv");
        ModifierKindsPath = Path.Combine(root, "ck2net", "gen", "base", "modifier-kinds.csv");
        SharedPathsPath = Path.Combine(root, "ck2net", "gen", "base", "shared-paths.csv");
        SeedsPath = Path.Combine(root, "ck2net", "gen", "base", "seeds.csv");
        EnumsPath = Path.Combine(root, "ck2net", "gen", "base", "enums.csv");
        ContentEnumsPath = Path.Combine(root, "ck2net", "gen", "enums.csv");
        FieldsPath = Path.Combine(root, "ck2net", "gen", "fields.csv");
        ManifestPath = Path.Combine(root, "ck2al", "gen", "out", "ck2al-manifest.csv");
        ModifiersPath = Path.Combine(root, "ck2net", "gen", "census", "modifier-keys-2026-12-01.csv");
        CensusPath = Path.Combine(root, "ck2net", "gen", "census", "events-decisions-2026-12-01.csv");
        ManifestLabel = Path.GetRelativePath(root, ManifestPath).Replace('\\', '/');
        OutPath = Path.Combine(root, "ck2net", "gen", "base", "members.csv");
        OutModifiersPath = Path.Combine(root, "ck2net", "gen", "base", "modifier-keys.csv");

        Bases = ParseCsv(BasesPath, "ck2net/gen/base/bases.csv");
        RequireColumns(Bases, new[]
        {
            "entity", "base", "shape", "engine_class", "content_kind", "size", "id_offset", "producer", "locator", "status", "note",
        }, "ck2net/gen/base/bases.csv");

        foreach (Row row in Bases)
        {
            string entity = Required(row, "entity");
            if (!Regex.IsMatch(entity, "^[a-z][a-z0-9_]*$"))
            {
                Fail("bases.csv: entity '" + entity + "' is not lower snake");
            }

            if (BaseByEntity.ContainsKey(entity))
            {
                Fail("bases.csv: duplicate entity '" + entity + "'");
            }

            string baseName = Required(row, "base");
            BaseByEntity[entity] = baseName;
            IdentityByEntity[entity] = Text(row, "identity");
            string shape = Required(row, "shape");
            if (shape != "handle-struct" && shape != "definition-class")
            {
                Fail("bases.csv: entity '" + entity + "' has shape '" + shape + "'");
            }

            ShapeByEntity[entity] = shape;
        }

        foreach (KeyValuePair<string, string> owner in CensusKindMap.Owners(
                     Bases.Select(row => new CensusKindRow(
                         "bases.csv row " + row.Line,
                         Text(row, "entity"),
                         Text(row, "content_kind"),
                         Text(row, CensusKindMap.OwnerColumn))),
                     Fail))
        {
            EntityByContentKind[owner.Key] = owner.Value;
        }

        var identityTypes = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            ["Id"] = "int", ["Ordinal"] = "int", ["Name"] = "string",
        };
        foreach (Row row in Bases)
        {
            string entity = Required(row, "entity");
            string where = "bases.csv row " + row.Line + " (" + entity + ")";
            string identity = Text(row, "identity");
            string identityType = Text(row, "identity_type");
            if (identity != "" && !identityTypes.ContainsKey(identity))
            {
                Fail(where + ": identity '" + identity + "' is not Id, Name or Ordinal");
            }

            if (identity == "" && identityType != "")
            {
                Fail(where + ": identity_type is set with no identity");
            }

            if (identity != "" && identityType != identityTypes[identity])
            {
                Fail(where + ": identity " + identity + " carries type '" + identityType + "', not " + identityTypes[identity]);
            }

            if (identity != "" && Text(row, "identity_evidence") == "")
            {
                Fail(where + ": identity " + identity + " has no identity_evidence");
            }

            string[] locs = { Text(row, "loc_title"), Text(row, "loc_description") };
            if (locs.Any(template => template != "") && Text(row, "loc_evidence") == "")
            {
                Fail(where + ": a loc key needs a loc_evidence citation");
            }

            foreach (string template in locs)
            {
                if (template == "")
                {
                    continue;
                }

                if (!Regex.IsMatch(template, "\\{(?:name|field:[a-z][a-z0-9_]*)\\}"))
                {
                    Fail(where + ": loc key '" + template + "' has no placeholder");
                }

                if (Regex.IsMatch(Regex.Replace(template, "\\{(?:name|field:[a-z][a-z0-9_]*)\\}", ""), "[{}]"))
                {
                    Fail(where + ": loc key '" + template + "' has an unbalanced or unknown placeholder");
                }
            }

            if (identity == "" && locs[0] == "" && locs[1] == "" && Text(row, "surface_note") == "")
            {
                Fail(where + ": answers with no identity, no loc key and no surface_note");
            }
        }

        Overrides = ParseCsv(OverridesPath, "ck2net/gen/base/overrides.csv");
        RequireColumns(Overrides, new[]
        {
            "source", "entity", "script", "member", "cs_type", "set", "set_witness", "exemption", "set_reason", "note", "status", "locator", "path",
        }, "ck2net/gen/base/overrides.csv");
        foreach (Row row in Overrides)
        {
            string source = Required(row, "source");
            string script = source == "manual" ? Text(row, "script") : Required(row, "script");
            string entity = Text(row, "entity");
            string status = Text(row, "status");
            if (status != "" && status != "hand" && status != "proved")
            {
                Fail("overrides.csv row " + row.Line + ": status '" + status + "' is not 'hand' or 'proved'");
            }

            if ((status == "hand" || status == "proved") && Text(row, "member") == "")
            {
                Fail("overrides.csv row " + row.Line + ": status=" + status + " names the member, and 'member' is empty");
            }

            string key = source + "\0" + entity + "\0" + script;
            if (OverrideByKey.ContainsKey(key))
            {
                Fail("overrides.csv row " + row.Line + ": duplicate override for " + source + "/" + entity + "/" + script);
            }

            OverrideByKey[key] = row;
            string scriptKey = source + "\0" + script;
            if (!OverrideByScript.TryGetValue(scriptKey, out List<Row>? list))
            {
                list = new List<Row>();
                OverrideByScript[scriptKey] = list;
            }

            list.Add(row);
        }

        ModifierKinds = ParseCsv(ModifierKindsPath, "ck2net/gen/base/modifier-kinds.csv");
        RequireColumns(ModifierKinds, new[] { "kind", "locator", "note" },
            "ck2net/gen/base/modifier-kinds.csv");

        Seeds = ParseCsv(SeedsPath, "ck2net/gen/base/seeds.csv");
        RequireColumns(Seeds, new[]
        {
            "source", "entity", "script", "member", "cs_type", "path", "get", "set", "set_reason", "locator", "note",
        }, "ck2net/gen/base/seeds.csv");

        List<Row> baseEnums = ParseCsv(EnumsPath, "ck2net/gen/base/enums.csv");
        List<Row> contentEnums = ParseCsv(ContentEnumsPath, "ck2net/gen/enums.csv");
        RequireColumns(contentEnums, new[] { "enum", "name", "value", "locator", "status" }, "ck2net/gen/enums.csv");
        var enumSeen = new Dictionary<string, HashSet<string>>(StringComparer.Ordinal);
        foreach (Row row in contentEnums.Concat(baseEnums))
        {
            string name = Required(row, "enum");
            string value = Required(row, "value");
            if (!enumSeen.TryGetValue(name, out HashSet<string>? values))
            {
                values = new HashSet<string>(StringComparer.Ordinal);
                enumSeen[name] = values;
            }

            if (!values.Add(value))
            {
                Fail(row.Source + " row " + row.Line + ": duplicate value " + value + " in enum " + name);
            }
        }

        foreach (Row row in contentEnums)
        {
            EnumOwned.Add(Text(row, "enum"));
        }

        foreach (Row row in baseEnums)
        {
            string name = Required(row, "enum");
            if (EnumOwned.Contains(name))
            {
                Fail("ck2net/gen/base/enums.csv row " + row.Line + ": enum " + name + " is already emitted from ck2net/gen/enums.csv");
            }
        }

        ContentKinds = ParseCsv(ContentKindsPath, "ck2net/gen/census/content-kinds-2026-11-30.csv");
        foreach (Row row in ContentKinds)
        {
            Match address = Regex.Match(Text(row, "ctor"), "FUN_([0-9a-fA-F]+)");
            CtorByKind[Required(row, "name")] = address.Success ? ToolCommon.ParseIntHex(address.Groups[1].Value) : null;
        }

        foreach (Row row in ParseCsv(ContentPath, "ck2net/gen/census/content-fields-2026-11-30.csv"))
        {
            string kind = Required(row, "kind");
            Match handler = Regex.Match(Text(row, "handler"), "^0x([0-9a-fA-F]+)$");
            if (!handler.Success)
            {
                continue;
            }

            if (!HandlersByKind.TryGetValue(kind, out HashSet<string>? set))
            {
                set = new HashSet<string>(StringComparer.Ordinal);
                HandlersByKind[kind] = set;
            }

            set.Add(handler.Groups[1].Value.ToLowerInvariant());
            if (!HandlerByKind.ContainsKey(kind))
            {
                HandlerByKind[kind] = handler.Groups[1].Value.ToLowerInvariant();
            }
        }

        Fields = ParseCsv(FieldsPath, "ck2net/gen/fields.csv");
        foreach (Row row in Fields)
        {
            _defaultByKindScript[Text(row, "kind") + "\0" + Text(row, "script")] = Text(row, "default");
        }

        Manifest = ParseCsv(ManifestPath, ManifestLabel);
        RequireColumns(Manifest, new[] { "id", "entry", "rva", "best_name" }, ManifestLabel);
        foreach (Row row in Manifest)
        {
            double entryValue = ToolCommon.JsNumber(Required(row, "entry"));
            double idValue = ToolCommon.JsNumber(Required(row, "id"));
            if (!ToolCommon.IsInteger(entryValue) || !ToolCommon.IsInteger(idValue))
            {
                Fail("ck2al-manifest.csv row " + row.Line + ": id/entry is not an integer");
            }

            long entry = (long)entryValue;
            if (_idByAddress.ContainsKey(entry))
            {
                Fail("ck2al-manifest.csv row " + row.Line + ": duplicate address " + row["entry"]);
            }

            _idByAddress[entry] = (long)idValue;
        }

        KnownIds = new HashSet<long>(_idByAddress.Values);
    }

    public string Text(Row row, string column)
    {
        return row[column].Trim();
    }

    public string Required(Row row, string column)
    {
        string value = Text(row, column);
        if (value == "")
        {
            Fail(row.Source + " row " + row.Line + ": '" + column + "' is empty");
        }

        return value;
    }

    public static string Hex(long value)
    {
        return "0x" + value.ToString("x");
    }

    public static string Pascal(string text)
    {
        return ToolCommon.Pascal(text);
    }

    public static string CsvLine(IEnumerable<string> values)
    {
        return string.Join(",", values.Select(QuoteCsv));
    }

    private static string QuoteCsv(string text)
    {
        return Regex.IsMatch(text, "[\",\\n\\r]") ? "\"" + text.Replace("\"", "\"\"") + "\"" : text;
    }

    public List<Row> ParseCsv(string path, string source)
    {
        string text = ToolCommon.ReadText(path);
        var rows = new List<List<string>>();
        var row = new List<string>();
        var field = new StringBuilder();
        bool quoted = false;
        for (int i = 0; i < text.Length; i += 1)
        {
            char ch = text[i];
            if (quoted)
            {
                if (ch == '"')
                {
                    if (i + 1 < text.Length && text[i + 1] == '"')
                    {
                        field.Append('"');
                        i += 1;
                    }
                    else
                    {
                        quoted = false;
                    }
                }
                else
                {
                    field.Append(ch);
                }

                continue;
            }

            if (ch == '"')
            {
                quoted = true;
                continue;
            }

            if (ch == ',')
            {
                row.Add(field.ToString());
                field.Clear();
                continue;
            }

            if (ch == '\n')
            {
                row.Add(field.ToString());
                field.Clear();
                if (row.Any(value => value != ""))
                {
                    rows.Add(row);
                }

                row = new List<string>();
                continue;
            }

            if (ch != '\r')
            {
                field.Append(ch);
            }
        }

        row.Add(field.ToString());
        if (row.Any(value => value != ""))
        {
            rows.Add(row);
        }

        if (quoted)
        {
            Fail(source + ": unterminated quoted field");
        }

        if (rows.Count == 0)
        {
            Fail(source + ": empty CSV");
        }

        List<string> header = rows[0];
        rows.RemoveAt(0);
        return rows.Select((values, index) =>
        {
            if (values.Count != header.Count)
            {
                Fail(source + " row " + (index + 2) + ": expected " + header.Count + " columns, found " + values.Count);
            }

            var record = new Dictionary<string, string>(StringComparer.Ordinal);
            for (int column = 0; column < header.Count; column += 1)
            {
                record[header[column]] = values[column];
            }

            return new Row(source, index + 2, record);
        }).ToList();
    }

    public void RequireColumns(List<Row> rows, string[] columns, string source)
    {
        if (rows.Count == 0)
        {
            Fail(source + ": no data rows");
        }

        List<string> present = rows[0].Columns.Where(key => !key.StartsWith("#", StringComparison.Ordinal)).ToList();
        foreach (string column in columns)
        {
            if (!present.Contains(column))
            {
                Fail(source + ": missing column '" + column + "'");
            }
        }
    }

    public string ContentDefault(string kind, string key, ContentType type)
    {
        if (type.Terminal == null)
        {
            return "";
        }

        string lookup = kind + "\0" + key;
        if (_defaultByKindScript.TryGetValue(lookup, out string? pilot) && pilot != "")
        {
            return pilot;
        }

        return _ctorDefaults.TryGetValue(lookup, out string? value) ? value : "";
    }

    public bool HasWitness(long address)
    {
        return _idByAddress.ContainsKey(address);
    }

    public long WitnessOf(long address, string context)
    {
        if (!_idByAddress.TryGetValue(address, out long id))
        {
            AddressesWithoutId.Add(Hex(address));
            Fail(context + ": cited address " + Hex(address) + " has no row in " + ManifestLabel + "; never write a witness by hand");
        }

        return id;
    }

    private const string LocatorTermPattern =
        "^(?:artifact:)?(?:[^\\s#]*[/])?(0x[0-9a-fA-F]+)(?:_FUN_[0-9a-fA-F]+\\.c)?(#L[0-9]+(?:-L[0-9]+)?)$";
    private const string BareTermPattern = "(0x[0-9a-fA-F]+#L[0-9]+(?:-L[0-9]+)?)";

    private static List<string> TermsOf(ImportBaseMembersSources sources, Row row)
    {
        return sources.Text(row, "locators").Split(';').Select(term => term.Trim()).Where(term => term != "").ToList();
    }

    private static List<string> DecompTerms(ImportBaseMembersSources sources, Row row)
    {
        var result = new List<string>();
        foreach (string term in TermsOf(sources, row))
        {
            string? normalized = sources.DecompTermOf(term);
            if (normalized != null)
            {
                result.Add(normalized);
            }
        }

        return result;
    }

    public string? DecompTermOf(string text)
    {
        Match match = Regex.Match(text.Trim(), LocatorTermPattern);
        return match.Success ? match.Groups[1].Value + match.Groups[2].Value : null;
    }

    public long? AddressOf(string locator)
    {
        Match match = Regex.Match(locator, "^(?:artifact:)?(?:[^#]*[/])?0x([0-9a-fA-F]+)(?:_FUN_|#L)");
        if (!match.Success)
        {
            return null;
        }

        return ToolCommon.ParseIntHex(match.Groups[1].Value);
    }

    private static long? LineOf(string locator)
    {
        Match match = Regex.Match(locator, "#L([0-9]+)");
        return match.Success ? (long)ToolCommon.JsNumber(match.Groups[1].Value) : null;
    }

    private string? BodyLine(Row row)
    {
        List<string> terms = DecompTerms(this, row).Where(term => LineOf(term) != 1).ToList();
        return terms.Count == 0 ? null : terms[terms.Count - 1];
    }

    public string CitedLine(Row row)
    {
        string? body = BodyLine(row);
        if (body != null)
        {
            return body;
        }

        List<string> terms = TermsOf(this, row);
        if (terms.Count == 0)
        {
            Fail(row.Source + " row " + row.Line + ": no locator for '" + row["key"] + "'");
        }

        return Regex.Replace(terms[0], "^artifact:", "");
    }

    public string RuntimeProvingLine(Row row)
    {
        string? body = BodyLine(row);
        if (body == null)
        {
            Fail(row.Source + " row " + row.Line + ": no proving body to cite for '" + row["key"] + "'");
        }

        return body;
    }

    public string ContentProvingLine(Row row)
    {
        long handler = ToolCommon.ParseIntHex(Text(row, "handler"));
        List<string> terms = DecompTerms(this, row).Where(term => LineOf(term) != 1).ToList();
        List<string> inHandler = terms.Where(term => AddressOf(term) == handler).ToList();
        if (inHandler.Count > 0)
        {
            return inHandler[inHandler.Count - 1];
        }

        if (terms.Count > 0)
        {
            return terms[terms.Count - 1];
        }

        List<Match> bare = TermsOf(this, row).Select(term => Regex.Match(term, BareTermPattern)).Where(match => match.Success).ToList();
        if (bare.Count == 0)
        {
            Fail(row.Source + " row " + row.Line + ": no proving line for '" + row["key"] + "'");
        }

        return string.Join("; ", TermsOf(this, row).Select(term => Regex.Replace(term, "^artifact:", "")));
    }

    public string RuntimePathOfRow(Row row)
    {
        string raw = Text(row, "path");
        List<string> parts = raw.Split('+').Select(part => part.Trim()).ToList();
        string? pathRoot = parts.Count > 0 ? parts[0] : null;
        if (parts.Count > 0)
        {
            parts.RemoveAt(0);
        }

        if (pathRoot != "character")
        {
            Fail(row.Source + " row " + row.Line + ": path root '" + pathRoot + "' is not the character root; 10.4 step 5 cannot place '" + row["key"] + "' in a Base - report this row");
        }

        if (parts.Count == 0)
        {
            Fail(row.Source + " row " + row.Line + ": proved row '" + row["key"] + "' has no offset in its path");
        }

        foreach (string part in parts)
        {
            if (!Regex.IsMatch(part, "^0x[0-9a-fA-F]+$"))
            {
                Fail(row.Source + " row " + row.Line + ": path step '" + part + "' is not a hex offset");
            }
        }

        string type = Text(row, "cs_type");
        if (!RuntimeTerminals.TryGetValue(type, out RuntimeTerminal? terminal))
        {
            Fail(row.Source + " row " + row.Line + ": cs_type '" + type + "' has no path terminal");
        }

        double width = ToolCommon.JsNumber(Text(row, "width"));
        if (width != terminal!.Width)
        {
            Fail(row.Source + " row " + row.Line + ": cs_type " + type + " has width " +
                 ToolCommon.JsNumberToString(width) + ", not " + terminal.Width);
        }

        string joined = string.Join("", parts.Select(part => "@" + part + "*"));
        return Regex.Replace(joined, "\\*$", "") + ":" + terminal.Terminal;
    }
}
