using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class GenContent
{
    private static readonly string[] KindColumns =
    {
        "kind", "family", "loader_id", "wrapper", "shape", "nest", "dir_index", "ctor_id",
        "size", "ctor_args", "name_offset", "id_rule", "id_field", "id_width", "id_scan", "prepare_id",
        "registry", "insert", "insert_id", "push_id", "category_field", "category_base",
        "category_stride", "parent_kind", "parent_create_id", "parent_container",
        "parent_field", "finaliser_id", "finaliser_scope", "save", "save_locator",
        "consumer", "engine_after_insert", "requires", "status", "locators", "note",
        "id_vector", "find", "find_id",
    };

    private static readonly string[] FieldColumns =
    {
        "kind", "script", "cs", "type", "offset", "width", "default", "clears", "access",
        "write", "locator", "status", "doc",
    };

    private static readonly HashSet<string> Writers = new(StringComparer.Ordinal)
    {
        "raw", "engine-string", "engine-string-list", "engine-option-list", "clause-into-compound", "loc-key",
        "job-title-action-list", "parent-name", "constant-int32",
        "trait-visibility", "trait-string-alias", "event-modifier-name", "int32-alias", "years-alias",
        "graphical-culture-list", "graphical-culture-single", "graphical-culture-append",
        "culture-name-list", "culture-ref", "pointer-trigger", "weighted-block",
        "council-voting-list", "special-troop-name",
        "bit-flag", "holding-index-list", "tier-list", "cost-flag",
        "token-list", "upgrade-ref-list", "stage-list", "string-map",
        "int-token-list", "int-list", "int-list-list", "token-id-string", "date-string",
        "object-list", "sub-object", "pointer-ref", "trait-list", "trigger-map",
    };

    // Alias writers share an engine slot with a canonical width>0 row, so they are accepted on
    // the type whose canonical row they alias (never as a second width>0 row).
    private static readonly Dictionary<string, string[]> AliasWriters = new(StringComparer.Ordinal)
    {
        ["int32"] = new[] { "trait-visibility", "int32-alias", "years-alias" },
        ["loc-key"] = new[] { "trait-string-alias" },
        ["graphical-culture-ref"] = new[] { "graphical-culture-append" },
        ["token-list"] = new[] { "int-token-list" },
    };

    private static readonly Dictionary<string, string> ExpectedWriter = new(StringComparer.Ordinal)
    {
        ["int8"] = "raw",
        ["int32"] = "raw",
        ["int64"] = "raw",
        ["bool"] = "raw",
        ["float"] = "raw",
        ["string"] = "engine-string",
        ["string-list"] = "engine-string-list",
        ["option-list"] = "engine-option-list",
        ["loc-key-list"] = "engine-string-list",
        ["clause-trigger"] = "clause-into-compound",
        ["clause-effect"] = "clause-into-compound",
        ["action-list"] = "job-title-action-list",
        ["loc-key"] = "loc-key",
        ["parent-name"] = "parent-name",
        ["const-int32"] = "constant-int32",
        ["event-modifier-name"] = "event-modifier-name",
        ["graphical-culture-list"] = "graphical-culture-list",
        ["graphical-culture-ref"] = "graphical-culture-single",
        ["name-list"] = "culture-name-list",
        ["culture-ref"] = "culture-ref",
        ["clause-trigger-pointer"] = "pointer-trigger",
        ["weighted-block"] = "weighted-block",
        ["council-voting-list"] = "council-voting-list",
        ["special-troop-name"] = "special-troop-name",
        ["bit-flag"] = "bit-flag",
        ["holding-index-list"] = "holding-index-list",
        ["tier-list"] = "tier-list",
        ["cost-flag"] = "cost-flag",
        ["token-list"] = "token-list",
        ["upgrade-ref-list"] = "upgrade-ref-list",
        ["stage-list"] = "stage-list",
        ["string-map"] = "string-map",
        ["int-token-list"] = "int-token-list",
        ["int-list"] = "int-list",
        ["int-list-list"] = "int-list-list",
        ["token-id"] = "token-id-string",
        ["date"] = "date-string",
        ["object-list"] = "object-list",
        ["sub-object"] = "sub-object",
        ["pointer-ref"] = "pointer-ref",
        ["trait-list"] = "trait-list",
        ["trigger-map"] = "trigger-map",
    };

    private static readonly string[] EnumColumns = { "enum", "name", "value", "locator", "status" };

    private static readonly Dictionary<string, string> Shapes = new(StringComparer.Ordinal)
    {
        ["A1"] = "A1", ["A2"] = "A2", ["A3"] = "A3", ["B"] = "B", ["C"] = "C", ["D"] = "D", ["E"] = "E",
    };

    private static readonly Dictionary<string, string> Nests = new(StringComparer.Ordinal)
    {
        ["none"] = "None", ["field"] = "Field", ["object"] = "Object",
    };

    private static readonly Dictionary<string, string> Scopes = new(StringComparer.Ordinal)
    {
        ["none"] = "None", ["object"] = "Object", ["collection"] = "Collection",
    };

    private static readonly Dictionary<string, string> Inserts = new(StringComparer.Ordinal)
    {
        ["hash+vector"] = "HashVector", ["token-hash+vector"] = "TokenHashVector", ["vector"] = "Vector",
        ["slot"] = "Slot", ["category"] = "Category", ["parent"] = "Parent", ["value"] = "Value",
        ["none"] = "None",
    };

    private static readonly Dictionary<string, string> IdRules = new(StringComparer.Ordinal)
    {
        ["none"] = "None", ["next_ordinal"] = "NextOrdinal", ["slot_index"] = "SlotIndex",
    };

    private static readonly Dictionary<string, string> IdScans = new(StringComparer.Ordinal)
    {
        ["none"] = "None", ["vector"] = "Vector", ["family"] = "Family",
    };

    private static readonly Dictionary<string, string> Saves = new(StringComparer.Ordinal)
    {
        ["none"] = "None", ["name"] = "Name", ["ordinal"] = "Ordinal", ["both"] = "NameAndOrdinal",
    };

    private static readonly Dictionary<string, string> AfterInsert = new(StringComparer.Ordinal)
    {
        ["none"] = "None", ["parse:vtable3"] = "ParseVtable3",
        ["after-insert: culture alias maps"] = "CultureAliasMaps",
    };

    private static readonly Dictionary<string, string> Finds = new(StringComparer.Ordinal)
    {
        ["none"] = "None", ["name-hash"] = "NameHash", ["name-scan"] = "NameScan",
        ["token-hash"] = "TokenHash", ["token-search"] = "TokenSearch",
        ["linear-scan"] = "LinearScan",
        ["token-scan"] = "TokenScan",
    };

    private static readonly Dictionary<string, string> Statuses = new(StringComparer.Ordinal)
    {
        ["proved"] = "Proved", ["inferred"] = "Inferred",
    };

    private static readonly Dictionary<string, string> Wrappers = new(StringComparer.Ordinal)
    {
        ["W0"] = "W0", ["W1"] = "W1", ["W2"] = "W2", ["W3"] = "W3", ["W4"] = "W4", ["W5"] = "W5",
    };

    private static readonly Dictionary<string, string> Access = new(StringComparer.Ordinal)
    {
        ["ctor"] = "kCtorArg", ["mod"] = "kMod", ["loader"] = "kLoader", ["derived"] = "kDerived", ["required"] = "kRequired",
        ["create-only"] = "kCreateOnly",
    };

    private static readonly Dictionary<string, FieldType> ValueTypes = new(StringComparer.Ordinal)
    {
        ["int8"] = new("Int8", "sbyte"),
        ["int32"] = new("Int32", "int"),
        ["int64"] = new("Int64", "long"),
        ["bool"] = new("Bool", "bool"),
        ["float"] = new("Float", "float"),
        ["string"] = new("String", "string"),
        ["string-list"] = new("StringList", "IList<string>"),
        ["clause-trigger"] = new("ClauseTrigger", "string"),
        ["clause-effect"] = new("ClauseEffect", "string"),
        ["loc-key"] = new("LocKey", "string"),
        ["option-list"] = new("OptionList", "IList<string>"),
        ["loc-key-list"] = new("LocKeyList", "IList<string>"),
        ["action-list"] = new("ActionList", "IList<string>"),
        ["parent-name"] = new("ParentName", "string"),
        ["const-int32"] = new("Int32", "int"),
        ["event-modifier-name"] = new("EventModifierName", "string"),
        ["graphical-culture-list"] = new("GraphicalCultureList", "IList<string>"),
        ["graphical-culture-ref"] = new("GraphicalCultureRef", "string"),
        ["name-list"] = new("NameList", "IList<string>"),
        ["culture-ref"] = new("CultureRef", "string"),
        ["clause-trigger-pointer"] = new("ClauseTriggerPointer", "string"),
        ["weighted-block"] = new("WeightedBlock", "string"),
        ["council-voting-list"] = new("CouncilVotingList", "IList<string>"),
        ["special-troop-name"] = new("SpecialTroopName", "string"),
        ["bit-flag"] = new("BitFlag", "bool"),
        ["holding-index-list"] = new("HoldingIndexList", "IList<string>"),
        ["tier-list"] = new("TierList", "IList<string>"),
        ["cost-flag"] = new("Bool", "bool"),
        ["token-list"] = new("TokenList", "IList<string>"),
        ["upgrade-ref-list"] = new("UpgradeRefList", "IList<string>"),
        ["stage-list"] = new("StageList", "object"),
        ["string-map"] = new("StringMap", "object"),
        ["int-token-list"] = new("TokenList", "IList<string>"),
        ["int-list"] = new("IntList", "IList<int>"),
        ["int-list-list"] = new("IntListList", "IList<IList<int>>"),
        ["token-id"] = new("TokenId", "string"),
        ["date"] = new("Date", "string"),
        ["object-list"] = new("ObjectList", "object"),
        ["sub-object"] = new("SubObject", "object"),
        ["pointer-ref"] = new("PointerRef", "string"),
        ["trait-list"] = new("TraitList", "IList<string>"),
        ["trigger-map"] = new("TriggerMap", "IList<CouncilVotingTrigger>"),
    };

    private sealed record FieldType(string Cpp, string? Cs, string? EnumName = null, int Bit = -1);

    private sealed class EnumValue
    {
        public string Member = "";
        public string Name = "";
        public long Value;
        public string Locator = "";
        public string Status = "";
    }

    private sealed class Field
    {
        public string Script = "";
        public string Cs = "";
        public string TypeText = "";
        public FieldType Type = null!;
        public long Offset;
        public long Width;
        public int Bit;
        public List<string> Access = new();
        public string Write = "";
        public string Locator = "";
        public string Status = "";
        public string Default = "";
        public string Clears = "";
        public string Doc = "";
    }

    private sealed class Registry
    {
        public long Rva;
        public long Indirect;
        public long Add;
        public long Count;
        public long Bucket;
        public long Buckets;
        public long Begin;
        public long End;
        public long Cap;
    }

    private sealed class Kind
    {
        public string KindName = "";
        public string Family = "";
        public string Base = "";
        public long Loader;
        public string Wrapper = "";
        public string Shape = "";
        public string Nest = "";
        public long DirIndex;
        public long Ctor;
        public long Size;
        public List<string> CtorArgs = new();
        public long NameOffset;
        public string IdRule = "";
        public long IdField;
        public long IdWidth;
        public string IdScan = "";
        public long IdVector;
        public long? Prepare;
        public Registry Registry = null!;
        public string Insert = "";
        public long? InsertId;
        public long? PushId;
        public long? Finaliser;
        public string FinaliserScope = "";
        public string Save = "";
        public string SaveLocator = "";
        public string Consumer = "";
        public string AfterInsert = "";
        public string Requires = "";
        public string Find = "";
        public long? FindId;
        public string ParentKind = "";
        public long? ParentCreateId;
        public string ParentContainer = "";
        public long ParentField;
        public string Status = "";
        public string Locators = "";
        public string Note = "";
        public List<Field> Fields = new();
    }

    private sealed class Output
    {
        public string Path = "";
        public string Text = "";
    }

    [DoesNotReturn]
    private static void Fail(string message)
    {
        throw new ToolException(message);
    }

    private static List<Dictionary<string, string>> ParseCsv(string text, string source)
    {
        var rows = new List<List<string>>();
        var row = new List<string>();
        var field = new StringBuilder();
        bool quoted = false;
        for (int index = 0; index < text.Length; index += 1)
        {
            char ch = text[index];
            if (quoted)
            {
                if (ch == '"')
                {
                    if (index + 1 < text.Length && text[index + 1] == '"')
                    {
                        field.Append('"');
                        index += 1;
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

        if (quoted)
        {
            Fail(source + ": unterminated quoted field");
        }

        row.Add(field.ToString());
        if (row.Any(value => value != ""))
        {
            rows.Add(row);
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

            var record = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                ["#source"] = source,
                ["#line"] = (index + 2).ToString(),
            };
            for (int column = 0; column < header.Count; column += 1)
            {
                record[header[column]] = values[column];
            }

            return record;
        }).ToList();
    }

    private static void RequireColumns(List<Dictionary<string, string>> rows, string[] columns, string source)
    {
        if (rows.Count == 0)
        {
            Fail(source + ": no header row");
        }

        List<string> present = rows[0].Keys.Where(key => !key.StartsWith("#", StringComparison.Ordinal)).ToList();
        foreach (string column in columns)
        {
            if (!present.Contains(column))
            {
                Fail(source + ": missing column '" + column + "'");
            }
        }
    }

    private static string Raw(Dictionary<string, string> row, string column)
    {
        return row.TryGetValue(column, out string? value) ? value : "";
    }

    private static string RequireText(Dictionary<string, string> row, string column)
    {
        string value = Raw(row, column).Trim();
        if (value == "")
        {
            Fail(row["#source"] + " row " + row["#line"] + ": '" + column + "' is empty");
        }

        return value;
    }

    private static string OptionalText(Dictionary<string, string> row, string column)
    {
        return Raw(row, column).Trim();
    }

    private static double ParseNumberValue(Dictionary<string, string> row, string column, bool allowNone, out long result)
    {
        string text = RequireText(row, column);
        if (allowNone && text == "none")
        {
            result = 0;
            return double.NaN;
        }

        double value = ToolCommon.JsNumber(text);
        if (!ToolCommon.IsInteger(value) || value < 0)
        {
            Fail(row["#source"] + " row " + row["#line"] + ": '" + column + "' is not a non-negative integer: '" + text + "'");
        }

        result = (long)value;
        return value;
    }

    private static long ParseNumber(Dictionary<string, string> row, string column)
    {
        ParseNumberValue(row, column, false, out long result);
        return result;
    }

    private static long? ParseOptionalNumber(Dictionary<string, string> row, string column)
    {
        double value = ParseNumberValue(row, column, true, out long result);
        return double.IsNaN(value) ? null : result;
    }

    private static long ParseIdWidth(Dictionary<string, string> row)
    {
        long width = ParseNumber(row, "id_width");
        if (width != 1 && width != 2 && width != 4)
        {
            Fail(row["#source"] + " row " + row["#line"] + ": id_width " + width + " is not 1, 2 or 4");
        }

        return width;
    }

    private static string MapValue(Dictionary<string, string> table, string text, Dictionary<string, string> row, string column)
    {
        if (!table.TryGetValue(text, out string? value))
        {
            Fail(row["#source"] + " row " + row["#line"] + ": unknown '" + column + "' value '" + text + "'");
        }

        return value;
    }

    private static string Hex(long value)
    {
        return "0x" + value.ToString("x");
    }

    private static string HexLiteral(long value)
    {
        return Hex(value) + "u";
    }

    private static string Quote(string text)
    {
        return "\"" + text.Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\n", "\\n") + "\"";
    }

    private static List<string> ParseAccess(string text, Dictionary<string, string> row)
    {
        List<string> tokens = text.Split('+').Select(token => token.Trim()).Where(token => token != "").ToList();
        if (tokens.Count == 0)
        {
            Fail(row["#source"] + " row " + row["#line"] + ": 'access' is empty");
        }

        return tokens.Select(token =>
        {
            if (!Access.TryGetValue(token, out string? flag))
            {
                Fail(row["#source"] + " row " + row["#line"] + ": unknown access token '" + token + "'");
            }

            return flag;
        }).ToList();
    }

    private static Registry ParseRegistry(string text, Dictionary<string, string> row)
    {
        List<string> parts = text.Split(';').Select(part => part.Trim()).Where(part => part != "").ToList();
        string root = parts.Count > 0 ? parts[0] : "";
        if (parts.Count > 0)
        {
            parts.RemoveAt(0);
        }

        Match match = Regex.Match(root, "^rva:(0x[0-9a-fA-F]+)$");
        if (!match.Success)
        {
            Fail(row["#source"] + " row " + row["#line"] + ": registry root must be 'rva:<hex>', got '" + root + "'");
        }

        var offsets = new Dictionary<string, long>(StringComparer.Ordinal);
        foreach (string part in parts)
        {
            Match pair = Regex.Match(part, "^([a-z]+)=(0x[0-9a-fA-F]+|[0-9]+)$");
            if (!pair.Success)
            {
                Fail(row["#source"] + " row " + row["#line"] + ": bad registry term '" + part + "'");
            }

            offsets[pair.Groups[1].Value] = (long)ToolCommon.JsNumber(pair.Groups[2].Value);
        }

        foreach (string key in new[] { "count", "bucket", "buckets", "begin", "end", "cap" })
        {
            if (!offsets.ContainsKey(key))
            {
                Fail(row["#source"] + " row " + row["#line"] + ": registry is missing '" + key + "'");
            }
        }

        long indirect = offsets.TryGetValue("indirect", out long indirectValue) ? indirectValue : 0;
        long add = offsets.TryGetValue("add", out long addValue) ? addValue : 0;
        if (indirect != 0 && indirect != 1)
        {
            Fail(row["#source"] + " row " + row["#line"] + ": registry 'indirect' is 0 or 1, got " + indirect);
        }

        return new Registry
        {
            Rva = (long)ToolCommon.JsNumber(match.Groups[1].Value),
            Indirect = indirect,
            Add = add,
            Count = offsets["count"],
            Bucket = offsets["bucket"],
            Buckets = offsets["buckets"],
            Begin = offsets["begin"],
            End = offsets["end"],
            Cap = offsets["cap"],
        };
    }

    private static FieldType ParseType(string text, Dictionary<string, string> row, HashSet<string> enums)
    {
        if (text == "bit-flag" || text.StartsWith("bit-flag:", StringComparison.Ordinal))
        {
            int bit = 0;
            if (text.StartsWith("bit-flag:", StringComparison.Ordinal))
            {
                if (!int.TryParse(text.Substring("bit-flag:".Length), out bit) || bit < 0 || bit > 8)
                {
                    Fail(row["#source"] + " row " + row["#line"] + ": bad bit-flag bit in '" + text + "'");
                }
            }

            return new FieldType("BitFlag", "bool", null, bit);
        }

        if (text.StartsWith("enum:", StringComparison.Ordinal))
        {
            string name = text.Substring("enum:".Length);
            if (!enums.Contains(name))
            {
                Fail(row["#source"] + " row " + row["#line"] + ": enum '" + name + "' has no rows in enums.csv");
            }

            return new FieldType("Enum", ToolCommon.Pascal(name), name);
        }

        if (!ValueTypes.TryGetValue(text, out FieldType? value))
        {
            Fail(row["#source"] + " row " + row["#line"] + ": unknown type '" + text + "'");
        }

        return value;
    }

    private static (List<Output> Outputs, int Kinds, int Fields) BuildContent(string root)
    {
        string manifestDir = Path.Combine(root, "ck2net", "gen");
        string kindsPath = Path.Combine(manifestDir, "kinds.csv");
        string fieldsPath = Path.Combine(manifestDir, "fields.csv");
        string enumsPath = Path.Combine(manifestDir, "enums.csv");
        string basesPath = Path.Combine(manifestDir, "base", "bases.csv");

        string kindsText = ToolCommon.ReadText(kindsPath);
        string fieldsText = ToolCommon.ReadText(fieldsPath);
        string enumsText = ToolCommon.ReadText(enumsPath);
        string kindsDigest = ToolCommon.Sha256Hex(kindsText);
        string fieldsDigest = ToolCommon.Sha256Hex(fieldsText);
        string enumsDigest = ToolCommon.Sha256Hex(enumsText);
        string manifestDigest = ToolCommon.Sha256Hex(kindsText + "\0" + fieldsText + "\0" + enumsText);

        List<Dictionary<string, string>> kindRows = ParseCsv(kindsText, "ck2net/gen/kinds.csv");
        List<Dictionary<string, string>> fieldRows = ParseCsv(fieldsText, "ck2net/gen/fields.csv");
        List<Dictionary<string, string>> enumRows = ParseCsv(enumsText, "ck2net/gen/enums.csv");
        RequireColumns(kindRows, KindColumns, "ck2net/gen/kinds.csv");
        RequireColumns(fieldRows, FieldColumns, "ck2net/gen/fields.csv");
        RequireColumns(enumRows, EnumColumns, "ck2net/gen/enums.csv");
        if (kindRows.Count == 0)
        {
            Fail("ck2net/gen/kinds.csv: no kind rows");
        }

        var enumOrder = new List<string>();
        var enums = new Dictionary<string, List<EnumValue>>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in enumRows)
        {
            string name = RequireText(row, "enum");
            string member = RequireText(row, "name");
            string locator = RequireText(row, "locator");
            string status = MapValue(Statuses, RequireText(row, "status"), row, "status");
            long value = ParseNumber(row, "value");
            if (!enums.TryGetValue(name, out List<EnumValue>? values))
            {
                values = new List<EnumValue>();
                enums[name] = values;
                enumOrder.Add(name);
            }

            if (values.Any(entry => entry.Member == member))
            {
                Fail("ck2net/gen/enums.csv row " + row["#line"] + ": duplicate " + name + "." + member);
            }

            if (values.Any(entry => entry.Value == value))
            {
                Fail("ck2net/gen/enums.csv row " + row["#line"] + ": duplicate value " + value + " in " + name);
            }

            values.Add(new EnumValue
            {
                Member = member,
                Name = ToolCommon.Pascal(member),
                Value = value,
                Locator = locator,
                Status = status,
            });
        }

        foreach (string name in enumOrder)
        {
            List<EnumValue> values = enums[name];
            values.Sort((left, right) => left.Value.CompareTo(right.Value));
            if (!Regex.IsMatch(name, "^[a-z][a-z0-9_]*$"))
            {
                Fail("enums.csv: enum name '" + name + "' is not lower snake");
            }
        }

        var enumNames = new HashSet<string>(enumOrder, StringComparer.Ordinal);
        var kindNames = new HashSet<string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in kindRows)
        {
            kindNames.Add(RequireText(row, "kind"));
        }

        foreach (Dictionary<string, string> field in fieldRows)
        {
            string fieldKind = RequireText(field, "kind");
            if (!kindNames.Contains(fieldKind))
            {
                Fail(field["#source"] + " row " + field["#line"] + ": kind '" + fieldKind + "' has no row in kinds.csv");
            }
        }

        var kinds = new List<Kind>();
        foreach (Dictionary<string, string> row in kindRows)
        {
            string kindName = RequireText(row, "kind");
            if (!Regex.IsMatch(kindName, "^[a-z][a-z0-9_]*$"))
            {
                Fail(row["#source"] + " row " + row["#line"] + ": kind '" + kindName + "' is not lower snake");
            }

            string shape = MapValue(Shapes, RequireText(row, "shape"), row, "shape");
            string insert = MapValue(Inserts, RequireText(row, "insert"), row, "insert");
            if (shape == "A1" && insert != "HashVector" && insert != "TokenHashVector")
            {
                Fail(row["#source"] + " row " + row["#line"] + ": shape A1 requires insert 'hash+vector' or 'token-hash+vector'");
            }
            if (shape == "A2" && insert != "Vector")
            {
                Fail(row["#source"] + " row " + row["#line"] + ": shape A2 (heap vector, no name hash) requires insert 'vector'");
            }

            long size = ParseNumber(row, "size");
            var fields = new List<Field>();
            foreach (Dictionary<string, string> field in fieldRows)
            {
                if (Raw(field, "kind") != kindName)
                {
                    continue;
                }

                string script = RequireText(field, "script");
                string csName = RequireText(field, "cs");
                string typeText = RequireText(field, "type");
                FieldType type = ParseType(typeText, field, enumNames);
                string locator = RequireText(field, "locator");
                string status = MapValue(Statuses, RequireText(field, "status"), field, "status");
                long offset = ParseNumber(field, "offset");
                long width = ParseNumber(field, "width");
                if (width != 0 && width != 1 && width != 2 && width != 4 && width != 8 && width != 0x18 && width != 0x20)
                {
                    Fail(field["#source"] + " row " + field["#line"] + ": width " + width + " is not 0, 1, 2, 4, 8, 0x18 or 0x20");
                }

                if (width > 0 && offset + width > size)
                {
                    Fail(field["#source"] + " row " + field["#line"] + ": " + script + " ends at " + Hex(offset + width) + ", past size " + Hex(size));
                }

                List<string> access = ParseAccess(RequireText(field, "access"), field);
                string write = RequireText(field, "write");
                if (type.Cpp == "BitFlag" && width != 0)
                {
                    Fail(field["#source"] + " row " + field["#line"] + ": a bit-flag field is one bit in a shared byte, so its width must be 0");
                }
                if (!Writers.Contains(write))
                {
                    Fail(field["#source"] + " row " + field["#line"] + ": unknown writer '" + write +
                         "'; the closed set is " + string.Join(", ", Writers) + "");
                }

                string expectedWriter = typeText.StartsWith("enum:", StringComparison.Ordinal) ? "raw" :
                    typeText.StartsWith("bit-flag", StringComparison.Ordinal) ? "bit-flag" : ExpectedWriter[typeText];
                bool aliasWriter = AliasWriters.TryGetValue(typeText, out string[]? allowedAlias) &&
                                   allowedAlias.Contains(write, StringComparer.Ordinal);
                if (write != expectedWriter && !aliasWriter)
                {
                    Fail(field["#source"] + " row " + field["#line"] + ": type " + typeText + " requires writer '" +
                         expectedWriter + "', not '" + write + "'");
                }
                if (aliasWriter && width != 0)
                {
                    Fail(field["#source"] + " row " + field["#line"] + ": alias writer '" + write +
                         "' requires width 0 (one width>0 row per engine slot)");
                }

                fields.Add(new Field
                {
                    Script = script,
                    Cs = csName,
                    TypeText = typeText,
                    Type = type,
                    Offset = offset,
                    Width = width,
                    Bit = type.Bit < 0 ? 0 : type.Bit,
                    Access = access,
                    Write = write,
                    Locator = locator,
                    Status = status,
                    Default = OptionalText(field, "default"),
                    Clears = OptionalText(field, "clears"),
                    Doc = OptionalText(field, "doc"),
                });
            }

            for (int index = 0; index < fields.Count; index += 1)
            {
                for (int other = index + 1; other < fields.Count; other += 1)
                {
                    if (fields[index].Script == fields[other].Script)
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": duplicate field '" + fields[index].Script + "'");
                    }

                    if (fields[index].Cs == fields[other].Cs)
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": duplicate C# name '" + fields[index].Cs + "'");
                    }
                }
            }

            fields.Sort((left, right) =>
            {
                long delta = left.Offset - right.Offset;
                if (delta != 0)
                {
                    return delta < 0 ? -1 : 1;
                }

                return string.CompareOrdinal(left.Script, right.Script) < 0 ? -1 : 1;
            });

            // A kind whose constructor takes neither the name nor an ordinal leaves ctor_args
            // empty (execution_method: FUN_140354810(obj) only; the object has no name field).
            List<string> ctorArgs = OptionalText(row, "ctor_args")
                .Split(',').Select(token => token.Trim()).Where(token => token != "").ToList();
            if (ctorArgs.Count == 0 && ParseNumber(row, "name_offset") != 0)
            {
                Fail(row["#source"] + " row " + row["#line"] + ": an empty ctor_args means the ctor takes no name, so name_offset must be 0");
            }
            var ctorFields = new List<string>();
            foreach (string token in ctorArgs)
            {
                if (token == "$name" || token == "$ordinal" || token == "$id" || token == "$group")
                {
                    continue;
                }

                if (token.StartsWith("$", StringComparison.Ordinal))
                {
                    Fail(row["#source"] + " row " + row["#line"] + ": unknown ctor token '" + token + "' (only $name, $ordinal, $id and $group are supplied)");
                }

                Field? field = fields.FirstOrDefault(candidate => candidate.Script == token);
                if (field == null)
                {
                    Fail(row["#source"] + " row " + row["#line"] + ": ctor token '" + token + "' has no field row");
                }

                if (!field.Access.Contains("kCtorArg"))
                {
                    Fail(row["#source"] + " row " + row["#line"] + ": ctor token '" + token + "' is not marked ctor access");
                }

                ctorFields.Add(token);
            }

            foreach (Field field in fields)
            {
                if (field.Access.Contains("kCtorArg") && !ctorFields.Contains(field.Script))
                {
                    Fail(row["#source"] + " row " + row["#line"] + ": field '" + field.Script + "' is ctor access but is absent from ctor_args");
                }
            }

            foreach (string column in new[]
                     {
                         "category_field", "category_base", "category_stride",
                     })
            {
                if (OptionalText(row, column) != "")
                {
                    Fail(row["#source"] + " row " + row["#line"] + ": '" + column + "' is set but shape C is not implemented by this generator");
                }
            }

            string parentKind = OptionalText(row, "parent_kind");
            string parentContainer = OptionalText(row, "parent_container");
            long? parentCreateId = OptionalText(row, "parent_create_id") == ""
                ? null
                : ParseNumber(row, "parent_create_id");
            long parentField = OptionalText(row, "parent_field") == ""
                ? 0
                : ParseNumber(row, "parent_field");
            bool hasParent = parentKind != "" || parentContainer != "" || parentCreateId != null ||
                             parentField != 0;
            if (shape == "D")
            {
                // Shape D is a pair: the parent row (law_group) carries no parent columns, the
                // child row (law) names its parent kind and links through the parent adapter.
                if (!hasParent)
                {
                    if (insert == "Parent")
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": insert 'parent' needs the parent_* columns");
                    }
                }
                else
                {
                    if (parentKind == "")
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": the child half of shape D requires 'parent_kind'");
                    }

                    if (parentField == 0)
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": the child half of shape D requires 'parent_field'");
                    }

                    if (parentCreateId == null)
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": the child half of shape D requires 'parent_create_id'");
                    }

                    if (!kindNames.Contains(parentKind))
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": parent_kind '" + parentKind + "' has no row in kinds.csv");
                    }

                    if (parentKind == kindName)
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": kind cannot be its own parent");
                    }

                    if (insert != "Parent")
                    {
                        Fail(row["#source"] + " row " + row["#line"] + ": the child half of shape D requires insert 'parent'");
                    }
                }
            }
            else if (hasParent)
            {
                Fail(row["#source"] + " row " + row["#line"] + ": parent columns are set but shape '" + shape + "' has no parent (only shape D does)");
            }

            if (ctorArgs.Contains("$id") && OptionalText(row, "id_rule") != "none")
            {
                Fail(row["#source"] + " row " + row["#line"] + ": ctor token '$id' is the object's identity, so id_rule must be none");
            }

            string find = MapValue(Finds, RequireText(row, "find"), row, "find");
            string findText = OptionalText(row, "find_id");
            long? findId = findText == "" ? null : ParseNumber(row, "find_id");
            if (find == "None" && findId != null)
            {
                Fail(row["#source"] + " row " + row["#line"] + ": find 'none' carries no find_id");
            }

            if (find == "LinearScan" && findId != null)
            {
                Fail(row["#source"] + " row " + row["#line"] + ": find 'linear-scan' is the plugin-side scan and carries no find_id");
            }

            if (find != "None" && find != "LinearScan" && findId == null)
            {
                Fail(row["#source"] + " row " + row["#line"] + ": find '" + find + "' requires find_id");
            }

            Registry registry = ParseRegistry(RequireText(row, "registry"), row);
            string baseEntity = OptionalText(row, "base");
            if (baseEntity == "")
            {
                baseEntity = kindName;
            }

            kinds.Add(new Kind
            {
                KindName = kindName,
                Family = RequireText(row, "family"),
                Base = baseEntity,
                Loader = ParseNumber(row, "loader_id"),
                Wrapper = MapValue(Wrappers, RequireText(row, "wrapper"), row, "wrapper"),
                Shape = shape,
                Nest = MapValue(Nests, RequireText(row, "nest"), row, "nest"),
                DirIndex = ParseNumber(row, "dir_index"),
                Ctor = ParseNumber(row, "ctor_id"),
                Size = size,
                CtorArgs = ctorArgs,
                NameOffset = ParseNumber(row, "name_offset"),
                IdRule = MapValue(IdRules, RequireText(row, "id_rule"), row, "id_rule"),
                IdField = ParseNumber(row, "id_field"),
                IdWidth = ParseIdWidth(row),
                IdScan = MapValue(IdScans, RequireText(row, "id_scan"), row, "id_scan"),
                IdVector = OptionalText(row, "id_vector") == "" ? 0 : ParseNumber(row, "id_vector"),
                Prepare = ParseOptionalNumber(row, "prepare_id"),
                Registry = registry,
                Insert = insert,
                InsertId = ParseOptionalNumber(row, "insert_id"),
                PushId = ParseOptionalNumber(row, "push_id"),
                Finaliser = ParseOptionalNumber(row, "finaliser_id"),
                FinaliserScope = MapValue(Scopes, RequireText(row, "finaliser_scope"), row, "finaliser_scope"),
                Save = MapValue(Saves, RequireText(row, "save"), row, "save"),
                SaveLocator = RequireText(row, "save_locator"),
                Consumer = RequireText(row, "consumer"),
                AfterInsert = MapValue(AfterInsert, RequireText(row, "engine_after_insert"), row, "engine_after_insert"),
                Requires = OptionalText(row, "requires"),
                Find = find,
                FindId = findId,
                ParentKind = parentKind,
                ParentCreateId = parentCreateId,
                ParentContainer = parentContainer,
                ParentField = parentField,
                Status = MapValue(Statuses, RequireText(row, "status"), row, "status"),
                Locators = RequireText(row, "locators"),
                Note = RequireText(row, "note"),
                Fields = fields,
            });
        }

        if (kinds.Select(kind => kind.KindName).Distinct(StringComparer.Ordinal).Count() != kinds.Count)
        {
            Fail("kinds.csv: duplicate kind");
        }

        kinds = kinds.OrderBy(kind => kind.KindName, StringComparer.Ordinal).ToList();

        List<Dictionary<string, string>> baseRows = ParseCsv(ToolCommon.ReadText(basesPath), "ck2net/gen/base/bases.csv");
        RequireColumns(baseRows, new[] { "entity", "base", "content_kind" }, "ck2net/gen/base/bases.csv");
        var baseEntities = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in baseRows)
        {
            string entity = RequireText(row, "entity");
            if (baseEntities.ContainsKey(entity))
            {
                Fail("ck2net/gen/base/bases.csv row " + row["#line"] + ": entity '" + entity + "' appears twice");
            }

            baseEntities[entity] = OptionalText(row, "shape");
        }

        var kindByBase = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Kind kind in kinds)
        {
            if (!baseEntities.TryGetValue(kind.Base, out string? shape))
            {
                Fail("ck2net/gen/kinds.csv kind '" + kind.KindName + "': base '" + kind.Base + "' has no row in " +
                     "ck2net/gen/base/bases.csv, so the kind has no Base to be its type");
            }

            if (shape != "" && shape != "definition-class")
            {
                Fail("ck2net/gen/kinds.csv kind '" + kind.KindName + "': base '" + kind.Base + "' is " + shape +
                     ", so the kind has no content Base to be its type");
            }

            if (kindByBase.TryGetValue(kind.Base, out string? other))
            {
                Fail("ck2net/gen/kinds.csv: base '" + kind.Base + "' is used by kind '" + other + "' and kind '" +
                     kind.KindName + "'");
            }

            kindByBase[kind.Base] = kind.KindName;
        }

        var kindsByRequiresToken = new Dictionary<string, List<string>>(StringComparer.Ordinal);
        void AddRequiresTarget(string token, string kindName)
        {
            if (token == "")
            {
                return;
            }

            if (!kindsByRequiresToken.TryGetValue(token, out List<string>? targets))
            {
                targets = new List<string>();
                kindsByRequiresToken[token] = targets;
            }

            if (!targets.Contains(kindName))
            {
                targets.Add(kindName);
            }
        }

        foreach (Kind kind in kinds)
        {
            AddRequiresTarget(kind.KindName, kind.KindName);
            AddRequiresTarget(kind.Family, kind.KindName);
        }

        foreach (Kind kind in kinds)
        {
            if (kind.Requires == "")
            {
                continue;
            }

            foreach (string part in kind.Requires.Split(';'))
            {
                string token = part.Trim();
                if (token == "" || !kindsByRequiresToken.TryGetValue(token, out List<string>? targets) ||
                    targets.Count <= 1)
                {
                    continue;
                }

                Fail("ck2net/gen/kinds.csv kind '" + kind.KindName + "': requires '" + token +
                     "' is ambiguous, matching kinds " + string.Join(", ", targets) +
                     "; a requires target must name one kind or one unique family");
            }
        }

        string Banner(string comment)
        {
            var lines = new List<string>
            {
                comment + " GENERATED FILE - do not edit. Regenerate with: " + ToolCommon.CommandLine("gen-content"),
                comment + " Source: ck2net/gen/kinds.csv " + kindsDigest + ", fields.csv " + fieldsDigest +
                ", enums.csv " + enumsDigest + ".",
                comment + " manifest sha256 " + manifestDigest + "; kinds " + kinds.Count + ", fields " +
                fieldRows.Count + ", enums " + enums.Count + ".",
            };
            return string.Join("\n", lines);
        }

        string CppKindInit(Kind kind)
        {
            List<Field> fields = kind.Fields;
            List<string> fieldLines = fields.Select(field =>
                "            { " + Quote(field.Script) + ", " + Quote(field.Cs) + ", " + HexLiteral(field.Offset) + ", " +
                HexLiteral(field.Width) + ", " + HexLiteral(field.Bit) + ", Ck2NetValueType::" + field.Type.Cpp + ", " + string.Join(" | ", field.Access) + ", " +
                "Ck2NetStatus::" + field.Status + ", " + Quote(field.Write) + ", " + Quote(field.Clears) + ", " +
                Quote(field.Default) + ", " + Quote(field.Locator) + " },").ToList();
            var constants = new List<string>
            {
                "        inline constexpr Ck2NetId kLoaderId = " + HexLiteral(kind.Loader) + ";",
                "        inline constexpr Ck2NetWrapper kWrapper = Ck2NetWrapper::" + kind.Wrapper + ";",
                "        inline constexpr std::uint32_t kDirIndex = " + HexLiteral(kind.DirIndex) + ";",
                "        inline constexpr Ck2NetId kCtorId = " + HexLiteral(kind.Ctor) + ";",
                "        inline constexpr Ck2NetId kPrepareId = " + (kind.Prepare == null ? "0u" : HexLiteral(kind.Prepare.Value)) + ";",
                "        inline constexpr Ck2NetId kInsertId = " + (kind.InsertId == null ? "0u" : HexLiteral(kind.InsertId.Value)) + ";",
                "        inline constexpr Ck2NetId kPushId = " + (kind.PushId == null ? "0u" : HexLiteral(kind.PushId.Value)) + ";",
                "        inline constexpr Ck2NetId kFinaliseId = " + (kind.Finaliser == null ? "0u" : HexLiteral(kind.Finaliser.Value)) + ";",
                "        inline constexpr std::uint32_t kSize = " + HexLiteral(kind.Size) + ";",
                "        inline constexpr std::uint32_t kRegistryRva = " + HexLiteral(kind.Registry.Rva) + ";",
                "        inline constexpr std::uint32_t kNameOffset = " + HexLiteral(kind.NameOffset) + ";",
                "        inline constexpr std::uint32_t kIdField = " + HexLiteral(kind.IdField) + ";",
                "        inline constexpr std::uint32_t kIdWidth = " + HexLiteral(kind.IdWidth) + ";",
                "        inline constexpr std::uint32_t kIdVector = " + HexLiteral(kind.IdVector) + ";",
                "        inline constexpr Ck2NetId kParentCreateId = " +
                (kind.ParentCreateId == null ? "0u" : HexLiteral(kind.ParentCreateId.Value)) + ";",
                "        inline constexpr std::uint32_t kParentField = " + HexLiteral(kind.ParentField) + ";",
                "        inline constexpr Ck2NetId kFindId = " +
                (kind.FindId == null ? "0u" : HexLiteral(kind.FindId.Value)) + ";",
                "",
            };
            foreach (Field field in fields)
            {
                constants.Add("        inline constexpr std::uint32_t kOffset" + field.Cs + " = " + HexLiteral(field.Offset) + ";");
                constants.Add("        inline constexpr std::uint32_t kWidth" + field.Cs + " = " + HexLiteral(field.Width) + ";");
            }

            var asserts = new List<string>
            {
                fields.Count == 0
                    ? "        static_assert(kFieldCount == 0u, \"a kind with no field row must carry a null table\");"
                    : "        static_assert(sizeof(kFields) / sizeof(kFields[0]) == kFieldCount, \"field table length does not match kFieldCount\");",
                "        static_assert(kNameOffset + 0x20u <= kSize, \"name_offset plus 0x20 exceeds kSize\");",
                "        static_assert(kRegistryRva != 0u, \"registry root must be non-zero\");",
            };
            if (kind.IdField != 0)
            {
                asserts.Add("        static_assert(kIdField + kIdWidth <= kSize, \"the ordinal runs past kSize\");");
            }

            foreach (Field field in fields)
            {
                asserts.Add("        static_assert(IsValidFieldWidth(kWidth" + field.Cs + "), \"" + field.Script + " has an invalid width\");");
                if (field.Width > 0)
                {
                    asserts.Add("        static_assert(kOffset" + field.Cs + " + kWidth" + field.Cs + " <= kSize, \"" +
                                field.Script + " exceeds kSize\");");
                }
            }

            var body = new List<string>
            {
                "    namespace " + kind.KindName,
                "    {",
                string.Join("\n", constants),
            };
            if (fields.Count == 0)
            {
                body.Add("        inline constexpr const Ck2NetFieldDesc* kFields = nullptr;");
            }
            else
            {
                body.Add("        inline constexpr Ck2NetFieldDesc kFields[] = {");
                body.Add(string.Join("\n", fieldLines));
                body.Add("        };");
            }

            body.Add("        inline constexpr std::uint32_t kFieldCount = " + fields.Count + "u;");
            body.Add("");
            body.Add(string.Join("\n", asserts));
            body.Add("");
            body.Add("        inline constexpr Ck2NetKindDesc kKind = {");
            body.Add("            " + Quote(kind.KindName) + ",");
            body.Add("            " + Quote(kind.Family) + ",");
            body.Add("            kLoaderId,");
            body.Add("            kWrapper,");
            body.Add("            kDirIndex,");
            body.Add("            Ck2NetShape::" + kind.Shape + ",");
            body.Add("            Ck2NetNest::" + kind.Nest + ",");
            body.Add("            kSize,");
            body.Add("            kCtorId,");
            body.Add("            kPrepareId,");
            body.Add("            kFinaliseId,");
            body.Add("            Ck2NetScope::" + kind.FinaliserScope + ",");
            body.Add("            { kRegistryRva, " + HexLiteral(kind.Registry.Indirect) + ", " + HexLiteral(kind.Registry.Add) + ", " +
                     HexLiteral(kind.Registry.Count) + ", " + HexLiteral(kind.Registry.Bucket) + ", " +
                     HexLiteral(kind.Registry.Buckets) + ", " + HexLiteral(kind.Registry.Begin) + ", " + HexLiteral(kind.Registry.End) + ", " +
                     HexLiteral(kind.Registry.Cap) + " },");
            body.Add("            { Ck2NetInsert::" + kind.Insert + ", kInsertId, kPushId },");
            body.Add("            Ck2NetIdRule::" + kind.IdRule + ",");
            body.Add("            kIdField,");
            body.Add("            kIdWidth,");
            body.Add("            kIdVector,");
            body.Add("            Ck2NetIdScan::" + kind.IdScan + ",");
            body.Add("            kNameOffset,");
            body.Add("            Ck2NetSave::" + kind.Save + ",");
            body.Add("            Ck2NetAfterInsert::" + kind.AfterInsert + ",");
            body.Add("            kFields,");
            body.Add("            kFieldCount,");
            body.Add("            " + Quote(kind.Requires) + ",");
            body.Add("            Ck2NetStatus::" + kind.Status + ",");
            body.Add("            " + Quote(string.Join(",", kind.CtorArgs)) + ",");
            body.Add("            { " + Quote(kind.ParentKind) + ", kParentCreateId, " +
                     Quote(kind.ParentContainer) + ", kParentField },");
            body.Add("            Ck2NetFind::" + kind.Find + ",");
            body.Add("            kFindId,");
            body.Add("        };");
            body.Add("    }");
            return string.Join("\n", body);
        }

        var headerLines = new List<string>
        {
            Banner("//"),
            "",
            "#ifndef CK2NET_CONTENT_TABLE_G_H",
            "#define CK2NET_CONTENT_TABLE_G_H",
            "",
            "#include <cstdint>",
            "#include <type_traits>",
            "",
            "namespace ck2net",
            "{",
            "    using Ck2NetId = std::uint32_t;",
            "",
            "    enum class Ck2NetValueType : std::uint8_t",
            "    {",
            "        Int8 = 0,",
            "        Int32 = 1,",
            "        Int64 = 2,",
            "        Bool = 3,",
            "        Float = 4,",
            "        String = 5,",
            "        StringList = 6,",
            "        Enum = 7,",
            "        ClauseTrigger = 8,",
            "        ClauseEffect = 9,",
            "        LocKey = 10,",
            "        OptionList = 11,",
            "        LocKeyList = 12,",
            "        ActionList = 13,",
            "        ParentName = 14,",
            "        EventModifierName = 15,",
            "        GraphicalCultureList = 16,",
            "        GraphicalCultureRef = 17,",
            "        NameList = 18,",
            "        CultureRef = 19,",
            "        ClauseTriggerPointer = 20,",
            "        WeightedBlock = 21,",
            "        CouncilVotingList = 22,",
            "        SpecialTroopName = 23,",
            "        BitFlag = 24,",
            "        HoldingIndexList = 25,",
            "        TierList = 26,",
            "        TokenList = 27,",
            "        UpgradeRefList = 28,",
            "        StageList = 29,",
            "        StringMap = 30,",
            "        IntList = 31,",
            "        IntListList = 32,",
            "        TokenId = 33,",
            "        Date = 34,",
            "        ObjectList = 35,",
            "        SubObject = 36,",
            "        PointerRef = 37,",
            "        TraitList = 38,",
            "        TriggerMap = 39,",
            "    };",
            "",
            "    inline constexpr std::uint8_t kCtorArg = 1u << 0;",
            "    inline constexpr std::uint8_t kMod = 1u << 1;",
            "    inline constexpr std::uint8_t kLoader = 1u << 2;",
            "    inline constexpr std::uint8_t kDerived = 1u << 3;",
            "    inline constexpr std::uint8_t kRequired = 1u << 4;",
            "    inline constexpr std::uint8_t kCreateOnly = 1u << 5;",
            "",
            "    enum class Ck2NetShape : std::uint8_t { A1 = 0, A2 = 1, A3 = 2, B = 3, C = 4, D = 5, E = 6 };",
            "    enum class Ck2NetNest : std::uint8_t { None = 0, Field = 1, Object = 2 };",
            "    enum class Ck2NetScope : std::uint8_t { None = 0, Object = 1, Collection = 2 };",
            "    enum class Ck2NetInsert : std::uint8_t { None = 0, HashVector = 1, Vector = 2, Slot = 3, Category = 4, Parent = 5, Value = 6, TokenHashVector = 7 };",
            "    enum class Ck2NetIdRule : std::uint8_t { None = 0, NextOrdinal = 1, SlotIndex = 2 };",
            "    enum class Ck2NetIdScan : std::uint8_t { None = 0, Vector = 1, Family = 2 };",
            "    enum class Ck2NetSave : std::uint8_t { None = 0, Name = 1, Ordinal = 2, NameAndOrdinal = 3 };",
            "    enum class Ck2NetAfterInsert : std::uint8_t { None = 0, ParseVtable3 = 1, CultureAliasMaps = 2 };",
            "    enum class Ck2NetFind : std::uint8_t { None = 0, NameHash = 1, TokenHash = 2, TokenSearch = 3, NameScan = 4, LinearScan = 5, TokenScan = 6 };",
            "    enum class Ck2NetWrapper : std::uint8_t { W0 = 0, W1 = 1, W2 = 2, W3 = 3, W4 = 4, W5 = 5 };",
            "    enum class Ck2NetStatus : std::uint8_t { Proved = 0, Inferred = 1 };",
            "",
            "    struct Ck2NetFieldDesc",
            "    {",
            "        const char* script;",
            "        const char* name;",
            "        std::uint32_t offset;",
            "        std::uint32_t width;",
            "        std::uint8_t bit;      // a bit-flag field's bit index in the byte at offset",
            "        Ck2NetValueType type;",
            "        std::uint8_t access;",
            "        Ck2NetStatus status;",
            "        const char* write;",
            "        const char* clears;",
            "        const char* defaultValue;",
            "        const char* locator;",
            "    };",
            "",
            "    struct Ck2NetRegistryDesc",
            "    {",
            "        std::uint32_t rva;",
            "        std::uint32_t indirect; // 1: the rva holds a pointer to the registry object; 0: the rva is the object",
            "        std::uint32_t add;      // added to the resolved root, so a registry inside a larger object can be named",
            "        std::uint32_t count;",
            "        std::uint32_t bucket;",
            "        std::uint32_t buckets;",
            "        std::uint32_t begin;",
            "        std::uint32_t end;",
            "        std::uint32_t cap;",
            "    };",
            "",
            "    struct Ck2NetInsertDesc",
            "    {",
            "        Ck2NetInsert kind;",
            "        Ck2NetId helper;",
            "        Ck2NetId push;",
            "    };",
            "",
            "    struct Ck2NetParentDesc",
            "    {",
            "        const char* kind;       // the parent kind name, empty when none",
            "        Ck2NetId createId;      // the loader's find-or-create+attach helper",
            "        const char* container;  // the parent registry, as manifest text",
            "        std::uint32_t field;    // the child object's parent pointer field",
            "    };",
            "",
            "    struct Ck2NetKindDesc",
            "    {",
            "        const char* kind;",
            "        const char* family;",
            "        Ck2NetId loader;",
            "        Ck2NetWrapper wrapper;",
            "        std::uint32_t dirIndex;",
            "        Ck2NetShape shape;",
            "        Ck2NetNest nest;",
            "        std::uint32_t size;",
            "        Ck2NetId ctor;",
            "        Ck2NetId prepare;",
            "        Ck2NetId finaliser;",
            "        Ck2NetScope finaliserScope;",
            "        Ck2NetRegistryDesc registry;",
            "        Ck2NetInsertDesc insert;",
            "        Ck2NetIdRule idRule;",
            "        std::uint32_t idField;",
            "        std::uint32_t idWidth; // the store's width for idField: 1, 2 or 4 bytes",
            "        std::uint32_t idVector; // shape E: the u32 identity vector beside the values, 0 = none",
            "        Ck2NetIdScan idScan;",
            "        std::uint32_t nameOffset;",
            "        Ck2NetSave save;",
            "        Ck2NetAfterInsert afterInsert;",
            "        const Ck2NetFieldDesc* fields;",
            "        std::uint32_t fieldCount;",
            "        const char* requiresKinds; // a semicolon list; named so it is not the requires keyword",
            "        Ck2NetStatus status;",
            "        const char* ctorArgs;      // the ctor's argument list: $name, $ordinal, $id, then fields",
            "        Ck2NetParentDesc parent;   // shape D: the parent kind and the link helper",
            "        Ck2NetFind find;           // registry lookup shape: name hash, token hash or token search",
            "        Ck2NetId findId;           // CK2AL id of the engine finder the shape calls",
            "    };",
            "",
            "    static_assert(std::is_standard_layout_v<Ck2NetFieldDesc>);",
            "    static_assert(std::is_trivially_copyable_v<Ck2NetFieldDesc>);",
            "    static_assert(std::is_standard_layout_v<Ck2NetRegistryDesc>);",
            "    static_assert(std::is_trivially_copyable_v<Ck2NetRegistryDesc>);",
            "    static_assert(std::is_standard_layout_v<Ck2NetInsertDesc>);",
            "    static_assert(std::is_trivially_copyable_v<Ck2NetInsertDesc>);",
            "    static_assert(std::is_standard_layout_v<Ck2NetParentDesc>);",
            "    static_assert(std::is_trivially_copyable_v<Ck2NetParentDesc>);",
            "    static_assert(std::is_standard_layout_v<Ck2NetKindDesc>);",
            "    static_assert(std::is_trivially_copyable_v<Ck2NetKindDesc>);",
            "",
            "    inline constexpr bool IsValidFieldWidth(std::uint32_t width)",
            "    {",
            "        return width == 0u || width == 1u || width == 2u || width == 4u || width == 8u || width == 0x18u || width == 0x20u;",
            "    }",
            "",
            "    namespace content",
            "    {",
            string.Join("\n\n", kinds.Select(CppKindInit)),
            "",
            "        inline constexpr const Ck2NetKindDesc* kKinds[] = {",
        };
        foreach (Kind kind in kinds)
        {
            headerLines.Add("            &" + kind.KindName + "::kKind,");
        }

        headerLines.Add("        };");
        headerLines.Add("        inline constexpr std::uint32_t kKindCount = " + kinds.Count + "u;");
        headerLines.Add("    }");
        headerLines.Add("}");
        headerLines.Add("");
        headerLines.Add("#endif // CK2NET_CONTENT_TABLE_G_H");
        headerLines.Add("");
        string header = string.Join("\n", headerLines);

        var cppLines = new List<string>
        {
            Banner("//"),
            "",
            "#include \"ck2net_content_table.g.h\"",
            "",
            "namespace ck2net::content",
            "{",
            "    static_assert(kKindCount == " + kinds.Count + "u, \"the generated kind count drifted\");",
            "}",
            "",
        };
        string cpp = string.Join("\n", cppLines);

        string EnumBlock(string name, List<EnumValue> values)
        {
            var lines = new List<string>();
            List<string> locators = values.Select(value => value.Locator).Distinct(StringComparer.Ordinal).ToList();
            string shared = locators.Count == 1 ? locators[0] : "";
            lines.Add("    /// <summary>" + ToolCommon.Pascal(name) + " values" +
                      (shared != "" ? "; one locator covers all of them: " + shared : "") +
                      ". Proved or inferred status and each locator live in ck2net/gen/enums.csv.</summary>");
            lines.Add("    public enum " + ToolCommon.Pascal(name));
            lines.Add("    {");
            foreach (EnumValue value in values)
            {
                lines.Add("        " + value.Name + " = " + value.Value + ",");
            }

            lines.Add("    }");
            return string.Join("\n", lines);
        }

        var csLines = new List<string>
        {
            Banner("//"),
            "",
            "#nullable enable",
            "",
            "using System;",
            "using System.Collections;",
            "using System.Collections.Generic;",
            "",
            "namespace Ck2Net.Api.Content",
            "{",
        };
        foreach (string name in enumOrder)
        {
            csLines.Add(EnumBlock(name, enums[name]));
            csLines.Add("");
        }

        csLines.AddRange(new[]
        {
            "    public readonly struct ContentValue",
            "    {",
            "        public ContentValue(string field, object? value)",
            "        {",
            "            Field = field;",
            "            Value = value;",
            "        }",
            "",
            "        public string Field { get; }",
            "",
            "        public object? Value { get; }",
            "    }",
            "",
            "    public abstract class ContentDefinition",
            "    {",
            "        private readonly List<ContentValue> _values = new List<ContentValue>();",
            "        private readonly Dictionary<string, IContentList> _lists =",
            "            new Dictionary<string, IContentList>(StringComparer.Ordinal);",
            "",
            "        protected ContentDefinition(string contentKind)",
            "        {",
            "            ContentKind = contentKind;",
            "        }",
            "",
            "        public string ContentKind { get; }",
            "",
            "        public IReadOnlyList<ContentValue> Values => _values;",
            "",
            "        // The leading Values entries a prefill from an existing definition recorded; a",
            "        // declaration sends only what the builder set after this boundary.",
            "        internal int PrefillBaseline { get; private set; }",
            "",
            "        internal void PrefillValue(string field, object? value) => Set(field, value);",
            "",
            "        internal IList<string> PrefillList(string field) => List(field);",
            "",
            "        internal void SealPrefill() => PrefillBaseline = _values.Count;",
            "",
            "        protected void Set(string field, object? value)",
            "        {",
            "            _values.Add(new ContentValue(field, value));",
            "            if (_lists.TryGetValue(field, out IContentList? list))",
            "                list.Sync(value);",
            "        }",
            "",
            "        protected IList<string> List(string field) => ListOf<string>(field);",
            "",
            "        protected IList<T> ListOf<T>(string field)",
            "        {",
            "            if (_lists.TryGetValue(field, out IContentList? existing))",
            "            {",
            "                if (existing is ContentList<T> typed)",
            "                    return typed;",
            "                throw new InvalidOperationException(\"ck2net: list field '\" + field +",
            "                    \"' is already held as \" + existing.GetType().Name + \", not IList<\" +",
            "                    typeof(T).Name + \">\");",
            "            }",
            "",
            "            var list = new ContentList<T>(this, field, LatestRecorded<T>(field));",
            "            _lists.Add(field, list);",
            "            return list;",
            "        }",
            "",
            "        private T[]? LatestRecorded<T>(string field)",
            "        {",
            "            for (int index = _values.Count - 1; index >= 0; index -= 1)",
            "            {",
            "                if (!string.Equals(_values[index].Field, field, StringComparison.Ordinal))",
            "                    continue;",
            "                object? recorded = _values[index].Value;",
            "                if (recorded is T[] items)",
            "                    return items;",
            "                if (recorded == null)",
            "                    return null;",
            "                throw new InvalidCastException(\"ck2net: \" + field + \" recorded \" +",
            "                    recorded.GetType().Name + \", not \" + typeof(T[]).Name);",
            "            }",
            "            return null;",
            "        }",
            "",
            "        private interface IContentList",
            "        {",
            "            void Sync(object? value);",
            "        }",
            "",
            "        private sealed class ContentList<T> : IList<T>, IContentList",
            "        {",
            "            private readonly ContentDefinition _owner;",
            "            private readonly string _field;",
            "            private readonly List<T> _items = new List<T>();",
            "",
            "            internal ContentList(ContentDefinition owner, string field, T[]? initial)",
            "            {",
            "                _owner = owner;",
            "                _field = field;",
            "                if (initial != null)",
            "                    _items.AddRange(initial);",
            "            }",
            "",
            "            public T this[int index]",
            "            {",
            "                get => _items[index];",
            "                set",
            "                {",
            "                    _items[index] = value;",
            "                    Record();",
            "                }",
            "            }",
            "",
            "            public int Count => _items.Count;",
            "",
            "            public bool IsReadOnly => false;",
            "",
            "            public void Add(T item)",
            "            {",
            "                _items.Add(item);",
            "                Record();",
            "            }",
            "",
            "            public void Clear()",
            "            {",
            "                _items.Clear();",
            "                Record();",
            "            }",
            "",
            "            public bool Contains(T item) => _items.Contains(item);",
            "",
            "            public void CopyTo(T[] array, int arrayIndex) => _items.CopyTo(array, arrayIndex);",
            "",
            "            public IEnumerator<T> GetEnumerator() => _items.GetEnumerator();",
            "",
            "            public int IndexOf(T item) => _items.IndexOf(item);",
            "",
            "            public void Insert(int index, T item)",
            "            {",
            "                _items.Insert(index, item);",
            "                Record();",
            "            }",
            "",
            "            public bool Remove(T item)",
            "            {",
            "                bool removed = _items.Remove(item);",
            "                if (removed)",
            "                    Record();",
            "                return removed;",
            "            }",
            "",
            "            public void RemoveAt(int index)",
            "            {",
            "                _items.RemoveAt(index);",
            "                Record();",
            "            }",
            "",
            "            IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();",
            "",
            "            public void Sync(object? value)",
            "            {",
            "                if (value == null)",
            "                {",
            "                    _items.Clear();",
            "                    return;",
            "                }",
            "",
            "                if (value is T[] items)",
            "                {",
            "                    _items.Clear();",
            "                    _items.AddRange(items);",
            "                }",
            "            }",
            "",
            "            private void Record() => _owner.Set(_field, _items.ToArray());",
            "        }",
            "    }",
            "}",
            "",
        });
        string cs = string.Join("\n", csLines);

        var outputs = new List<Output>
        {
            new() { Path = Path.Combine(root, "ck2net", "Host", "native", "gen", "ck2net_content_table.g.h"), Text = header },
            new() { Path = Path.Combine(root, "ck2net", "Host", "native", "gen", "ck2net_content_table.g.cpp"), Text = cpp },
            new() { Path = Path.Combine(root, "ck2net", "Api", "Content", "ContentDefinitions.g.cs"), Text = cs },
        };
        return (outputs, kinds.Count, fieldRows.Count);
    }

    public static int Run(string root, string[] flags)
    {
        (List<Output> outputs, int kinds, int fields) = BuildContent(root);
        if (flags.Contains("--check"))
        {
            bool failed = false;
            foreach (Output output in outputs)
            {
                string committed;
                try
                {
                    committed = ToolCommon.ReadText(output.Path);
                }
                catch (FileNotFoundException)
                {
                    Console.Error.WriteLine("missing " + output.Path + "; run: " + ToolCommon.CommandLine("gen-content"));
                    failed = true;
                    continue;
                }

                if (committed != output.Text)
                {
                    Console.Error.WriteLine(output.Path + " does not match the manifest; run: " + ToolCommon.CommandLine("gen-content"));
                    failed = true;
                }
            }

            if (failed)
            {
                return 1;
            }

            Console.WriteLine("generated content tables match the manifest (" + kinds + " kinds, " + fields + " fields)");
            return 0;
        }

        foreach (Output output in outputs)
        {
            ToolCommon.WriteText(output.Path, output.Text);
            Console.WriteLine("wrote " + output.Path);
        }

        return 0;
    }
}
