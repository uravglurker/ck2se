using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.Globalization;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public sealed class Row
{
    private readonly Dictionary<string, string> _values;

    public Row(string source, int line, Dictionary<string, string> values)
    {
        Source = source;
        Line = line;
        _values = values;
    }

    public string Source { get; }
    public int Line { get; }

    public string this[string column] => _values.TryGetValue(column, out string? value) ? value : "";

    public IEnumerable<string> Columns => _values.Keys;

    public string Label => Source + " row " + Line;

    public bool Applied { get; set; }

    public Row CloneWith(string column, string value)
    {
        var values = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (string key in _values.Keys)
        {
            values[key] = _values[key];
        }

        values[column] = value;
        return new Row(Source, Line, values);
    }
}

public sealed class GenerationContext
{
    public string Label = "";
    public HashSet<string> Enums = new(StringComparer.Ordinal);
    public HashSet<string> BaseNames = new(StringComparer.Ordinal);

    public GenerationContext WithLabel(string label)
    {
        return new GenerationContext { Label = label, Enums = Enums, BaseNames = BaseNames };
    }
}

public sealed class PathStep
{
    public string Kind = "";
    public long Operand;
    public long Call;
    public string Type = "";
}

public sealed class ParsedPath
{
    public List<PathStep> Steps = new();
    public string Terminal = "";
    public long? Mask;
}

public sealed class OpValue
{
    public string Kind = "";
    public long? Id;
}

public static class GenBaseTypesRules
{
    public static readonly string[] BaseColumns =
    {
        "entity", "base", "shape", "engine_class", "content_kind", "save", "save_evidence",
        "size", "id_offset", "producer", "locator", "status", "note",
        "identity", "identity_type", "identity_evidence", "loc_title", "loc_description",
        "loc_evidence", "surface_note",
    };

    public static readonly Dictionary<string, string> IdentityTypes = new(StringComparer.Ordinal)
    {
        ["Id"] = "int", ["Ordinal"] = "int", ["Name"] = "string",
    };

    public static readonly HashSet<string> SaveForms = new(StringComparer.Ordinal) { "none", "name", "ordinal", "both" };

    public static readonly HashSet<string> OrdinalSaves = new(StringComparer.Ordinal) { "ordinal", "both" };

    public static readonly string[] MemberColumns =
    {
        "entity", "base", "member", "script", "token_id", "source", "cs_type", "default",
        "path", "get", "set", "access", "status", "get_witness", "set_witness", "locator",
        "exemption", "set_reason", "note", "alias",
    };

    public static readonly string[] EnumColumns = { "enum", "name", "value", "locator", "status" };

    public static readonly HashSet<string> Shapes = new(StringComparer.Ordinal) { "handle-struct", "definition-class" };

    public static readonly HashSet<string> SourceTokens = new(StringComparer.Ordinal)
    {
        "runtime", "content", "link", "shared", "manual",
    };

    public static readonly HashSet<string> AccessTokens = new(StringComparer.Ordinal)
    {
        "get", "set", "ctor", "mod", "loader", "hand",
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
        "GetBag", "kEntity", "kExpectedHandMembers", "kHandMembers", "RawId",
        "Modifiers",
    };

    public static readonly HashSet<string> SurfaceMemberNames = new(StringComparer.Ordinal)
    {
        "Name", "Ordinal", "Title", "Description",
    };

    public static readonly HashSet<string> Keywords = new(
        ("abstract as base bool break byte case catch char checked class const continue decimal default " +
         "delegate do double else enum event explicit extern false finally fixed float for foreach goto if implicit in " +
         "int interface internal is lock long namespace new null object operator out override params private protected " +
         "public readonly ref return sbyte sealed short sizeof stackalloc static string struct switch this throw true " +
         "try typeof uint ulong unchecked unsafe ushort using virtual void volatile while").Split(' '),
        StringComparer.Ordinal);

    public sealed class Terminal
    {
        public string Cpp = "";
        public int Width;
        public HashSet<string> Cs = new(StringComparer.Ordinal);
    }

    public static readonly Dictionary<string, Terminal> Terminals = new(StringComparer.Ordinal)
    {
        ["i8"] = new() { Cpp = "kBaseTypeI8", Width = 1, Cs = new HashSet<string>(StringComparer.Ordinal) { "sbyte" } },
        ["u8"] = new() { Cpp = "kBaseTypeU8", Width = 1, Cs = new HashSet<string>(StringComparer.Ordinal) { "byte", "bool" } },
        ["i16"] = new() { Cpp = "kBaseTypeI16", Width = 2, Cs = new HashSet<string>(StringComparer.Ordinal) { "short" } },
        ["u16"] = new() { Cpp = "kBaseTypeU16", Width = 2, Cs = new HashSet<string>(StringComparer.Ordinal) { "ushort" } },
        ["i32"] = new() { Cpp = "kBaseTypeI32", Width = 4, Cs = new HashSet<string>(StringComparer.Ordinal) { "int" } },
        ["u32"] = new() { Cpp = "kBaseTypeU32", Width = 4, Cs = new HashSet<string>(StringComparer.Ordinal) { "uint" } },
        ["i64"] = new() { Cpp = "kBaseTypeI64", Width = 8, Cs = new HashSet<string>(StringComparer.Ordinal) { "long" } },
        ["u64"] = new() { Cpp = "kBaseTypeU64", Width = 8, Cs = new HashSet<string>(StringComparer.Ordinal) { "ulong" } },
        ["f32"] = new() { Cpp = "kBaseTypeF32", Width = 4, Cs = new HashSet<string>(StringComparer.Ordinal) { "float" } },
        ["ptr"] = new() { Cpp = "kBaseTypePtr", Width = 8, Cs = new HashSet<string>(StringComparer.Ordinal) },
        ["enum"] = new() { Cpp = "kBaseTypeI32", Width = 4, Cs = new HashSet<string>(StringComparer.Ordinal) },
    };

    public static readonly HashSet<string> Widenings = new(StringComparer.Ordinal)
    {
        "u8:ushort", "u8:int", "u8:uint", "u8:long", "u8:ulong",
        "u16:int", "u16:uint", "u16:long", "u16:ulong",
        "u32:long", "u32:ulong",
        "i8:short", "i8:int", "i8:long",
        "i16:int", "i16:long",
        "i32:long",
    };

    public static readonly Dictionary<string, string> CsTerminals = new(StringComparer.Ordinal)
    {
        ["sbyte"] = "i8",
        ["byte"] = "u8",
        ["bool"] = "u8",
        ["short"] = "i16",
        ["ushort"] = "u16",
        ["int"] = "i32",
        ["uint"] = "u32",
        ["long"] = "i64",
        ["ulong"] = "u64",
        ["float"] = "f32",
    };

    private static readonly Dictionary<string, string> SetSig = new(StringComparer.Ordinal)
    {
        ["sbyte"] = "kBaseSetI32",
        ["byte"] = "kBaseSetI32",
        ["bool"] = "kBaseSetI32",
        ["short"] = "kBaseSetI32",
        ["ushort"] = "kBaseSetI32",
        ["int"] = "kBaseSetI32",
        ["uint"] = "kBaseSetI32",
        ["long"] = "kBaseSetI64",
        ["ulong"] = "kBaseSetI64",
    };

    public static readonly Dictionary<string, string> RefuseCpp = new(StringComparer.Ordinal)
    {
        ["write-none"] = "kBaseRefuseWriteNone",
        ["no-mutator"] = "kBaseRefuseNoMutator",
        ["identity"] = "kBaseRefuseIdentity",
        ["derived"] = "kBaseRefuseDerived",
    };

    [DoesNotReturn]
    public static void Fail(string message)
    {
        throw new ToolException(message);
    }

    public static string Pascal(string text)
    {
        return ToolCommon.Pascal(text);
    }

    public static string CsvQuote(string text)
    {
        return Regex.IsMatch(text, "[\",\\n\\r]") ? "\"" + text.Replace("\"", "\"\"") + "\"" : text;
    }

    public static string Quote(string text)
    {
        return "\"" + text.Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\n", "\\n") + "\"";
    }

    public static string Hex(long value)
    {
        return "0x" + value.ToString("x", CultureInfo.InvariantCulture);
    }

    public static string HexLiteral(long value)
    {
        return Hex(value) + "u";
    }

    public static List<Row> ParseCsv(string text, string source)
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

            var record = new Dictionary<string, string>(StringComparer.Ordinal);
            for (int column = 0; column < header.Count; column += 1)
            {
                record[header[column]] = values[column];
            }

            return new Row(source, index + 2, record);
        }).ToList();
    }

    public static void RequireColumns(List<Row> rows, string[] columns, string source)
    {
        if (rows.Count == 0)
        {
            Fail(source + ": no header row");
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

    public static string RequireText(Row row, string column)
    {
        string value = row[column].Trim();
        if (value == "")
        {
            Fail(RowLabel(row) + ": '" + column + "' is empty");
        }

        return value;
    }

    public static string OptionalText(Row row, string column)
    {
        return row[column].Trim();
    }

    public static long ParseNumber(Row row, string column)
    {
        string text = RequireText(row, column);
        double value = ToolCommon.JsNumber(text);
        if (!ToolCommon.IsInteger(value) || value < 0)
        {
            Fail(RowLabel(row) + ": '" + column + "' is not a non-negative integer: '" + text + "'");
        }

        return (long)value;
    }

    public static string RowLabel(Row row)
    {
        return row.Label;
    }

    public static string MemberName(string text, Row? row = null)
    {
        string label = row == null ? "member" : RowLabel(row);
        if (!Regex.IsMatch(text, "^[A-Z][A-Za-z0-9_]*$"))
        {
            Fail(label + ": '" + text + "' is not a Pascal member name");
        }

        if (Keywords.Contains(text))
        {
            Fail(label + ": '" + text + "' is a C# keyword");
        }

        if (Reserved.Contains(text))
        {
            Fail(label + ": '" + text + "' is reserved by the generated Base");
        }

        return text;
    }

    public static string DerivedMember(string script, Row? row = null)
    {
        string label = row == null ? "script key" : RowLabel(row);
        string text = Pascal(script);
        if (text == "")
        {
            Fail(label + ": script key '" + script + "' produces an empty member name");
        }

        return MemberName(text, row);
    }

    public static OpValue ParseGetOp(string text, Row row)
    {
        string label = RowLabel(row);
        if (text == "raw" || text == "bag" || text == "hand" || text == "none")
        {
            return new OpValue { Kind = text };
        }

        Match call = Regex.Match(text, "^call:([0-9]+)$");
        if (call.Success)
        {
            double id = ToolCommon.JsNumber(call.Groups[1].Value);
            if (!ToolCommon.IsInteger(id) || id <= 0)
            {
                Fail(label + ": get call id must be positive");
            }

            return new OpValue { Kind = "call", Id = (long)id };
        }

        throw new ToolException(label + ": unknown get op '" + text + "'");
    }

    public static OpValue ParseSetOp(string text, Row row)
    {
        string label = RowLabel(row);
        if (text == "raw" || text == "bag" || text == "hand" || text == "refuse" || text == "none" || text == "do")
        {
            return new OpValue { Kind = text };
        }

        Match call = Regex.Match(text, "^call:([0-9]+)$");
        if (call.Success)
        {
            double id = ToolCommon.JsNumber(call.Groups[1].Value);
            if (!ToolCommon.IsInteger(id) || id <= 0)
            {
                Fail(label + ": set call id must be positive");
            }

            return new OpValue { Kind = "call", Id = (long)id };
        }

        throw new ToolException(label + ": unknown set op '" + text + "'");
    }

    public static ParsedPath ParsePath(string text, Row row)
    {
        string label = RowLabel(row);
        var steps = new List<PathStep>();
        string? terminal = null;
        long? mask = null;
        bool year = false;
        int index = 0;
        bool callSeen = false;
        while (index < text.Length)
        {
            if (mask != null)
            {
                Fail(label + ": a mask must end the path");
            }

            if (terminal != null && text[index] != '&' && !StartsWithAt(text, index, "%year"))
            {
                Fail(label + ": a terminal load must end the path");
            }

            if (StartsWithAt(text, index, "@0x"))
            {
                Match match = Regex.Match(text.Substring(index), "^@0x([0-9a-fA-F]+)");
                if (!match.Success)
                {
                    Fail(label + ": bad @ offset at '" + text.Substring(index) + "'");
                }

                steps.Add(new PathStep { Kind = "add", Operand = ParseHex(match.Groups[1].Value) });
                index += match.Value.Length;
                continue;
            }

            if (StartsWithAt(text, index, "call:"))
            {
                if (callSeen)
                {
                    Fail(label + ": a path may hold at most one call step");
                }

                Match match = Regex.Match(text.Substring(index), "^call:([0-9]+)");
                if (!match.Success)
                {
                    Fail(label + ": bad call step at '" + text.Substring(index) + "'");
                }

                double id = ToolCommon.JsNumber(match.Groups[1].Value);
                if (!ToolCommon.IsInteger(id) || id <= 0)
                {
                    Fail(label + ": a call step id must be positive");
                }

                callSeen = true;
                steps.Add(new PathStep { Kind = "call", Call = (long)id });
                index += match.Value.Length;
                continue;
            }

            if (text[index] == '*')
            {
                steps.Add(new PathStep { Kind = "deref" });
                index += 1;
                continue;
            }

            if (text[index] == ':')
            {
                if (terminal != null)
                {
                    Fail(label + ": a second terminal load in '" + text + "'");
                }

                Match match = Regex.Match(text.Substring(index), "^:([a-z0-9]+)");
                if (!match.Success)
                {
                    Fail(label + ": empty terminal type in '" + text + "'");
                }

                string name = match.Groups[1].Value;
                if (!Terminals.ContainsKey(name))
                {
                    Fail(label + ": unknown terminal type ':" + name + "'");
                }

                terminal = name;
                steps.Add(new PathStep { Kind = "load", Type = name });
                index += match.Value.Length;
                continue;
            }

            if (text[index] == '&')
            {
                if (terminal == null)
                {
                    Fail(label + ": a mask before the terminal load in '" + text + "'");
                }

                if (year)
                {
                    Fail(label + ": a mask cannot follow a date year in '" + text + "'");
                }

                Match match = Regex.Match(text.Substring(index), "^&(?:0x([0-9a-fA-F]+)|([0-9]+))");
                if (!match.Success)
                {
                    Fail(label + ": bad mask at '" + text.Substring(index) + "'");
                }

                if (mask != null)
                {
                    Fail(label + ": a path may hold at most one mask");
                }

                mask = match.Groups[1].Success ? ParseHex(match.Groups[1].Value) : (long)ToolCommon.JsNumber(match.Groups[2].Value);
                steps.Add(new PathStep { Kind = "mask", Operand = mask.Value });
                index += match.Value.Length;
                continue;
            }

            if (StartsWithAt(text, index, "%year"))
            {
                if (terminal == null)
                {
                    Fail(label + ": a date year before the terminal load in '" + text + "'");
                }

                if (year)
                {
                    Fail(label + ": a path may hold at most one date year");
                }

                if (terminal != "i32" && terminal != "u32")
                {
                    Fail(label + ": the date year reads a :i32 or :u32 load, not :" + terminal);
                }

                year = true;
                steps.Add(new PathStep { Kind = "dateyear" });
                index += "%year".Length;
                continue;
            }

            Fail(label + ": unknown path step at '" + text.Substring(index) + "'");
        }

        if (terminal == null)
        {
            Fail(label + ": path '" + text + "' has no terminal load");
        }

        if (steps.Count > 8)
        {
            Fail(label + ": path '" + text + "' has " + steps.Count + " steps, the cap is 8");
        }

        PathStep? terminalStep = steps.FirstOrDefault(step => step.Kind == "load");
        int loadIndex = terminalStep == null ? -1 : steps.IndexOf(terminalStep);
        for (int stepIndex = 0; stepIndex < steps.Count; stepIndex += 1)
        {
            if (steps[stepIndex].Kind == "load" && stepIndex != loadIndex)
            {
                Fail(label + ": a second terminal load in '" + text + "'");
            }
        }

        return new ParsedPath { Steps = steps, Terminal = terminal, Mask = mask };
    }

    private static bool StartsWithAt(string text, int index, string prefix)
    {
        return index + prefix.Length <= text.Length &&
               string.CompareOrdinal(text, index, prefix, 0, prefix.Length) == 0;
    }

    private static long ParseHex(string digits)
    {
        long value = 0;
        foreach (char ch in digits)
        {
            int digit = ch <= '9' ? ch - '0' : (char.ToLowerInvariant(ch) - 'a' + 10);
            value = value * 16 + digit;
        }

        return value;
    }

    public static HashSet<string> EnumNames(IEnumerable<Row> contentEnums, IEnumerable<Row> baseEnums)
    {
        var names = new HashSet<string>(StringComparer.Ordinal);
        foreach (Row row in contentEnums)
        {
            names.Add(Pascal(RequireText(row, "enum")));
        }

        foreach (Row row in baseEnums)
        {
            names.Add(Pascal(RequireText(row, "enum")));
        }

        return names;
    }

    public static string CsKind(string csType, GenerationContext context)
    {
        if (csType == "")
        {
            Fail(context.Label + ": empty cs_type on a generated member");
        }

        if (csType == "string")
        {
            return "string";
        }

        if (csType == "IList<string>" || csType == "IList<int>" || csType == "IList<long>")
        {
            return "list";
        }

        if (CsTerminals.ContainsKey(csType))
        {
            return "scalar";
        }

        if (context.Enums.Contains(csType))
        {
            return "enum";
        }

        if (context.BaseNames.Contains(csType))
        {
            return "base";
        }

        throw new ToolException(context.Label + ": unknown C# type '" + csType + "'");
    }

    public static string ContentBagType(Member member)
    {
        if (member.Unit == "milli")
        {
            return "int";
        }

        if (member.Unit == "q15")
        {
            return "long";
        }

        return member.CsType;
    }

    public static string ContentRecordedType(Member member, GenerationContext context)
    {
        if (member.Unit == "milli")
        {
            return "int";
        }

        if (member.Unit == "q15")
        {
            return "long";
        }

        if (member.CsType.StartsWith("IList<", StringComparison.Ordinal))
        {
            return member.CsType.Substring("IList<".Length, member.CsType.Length - "IList<".Length - 1) + "[]";
        }

        if (context.Enums.Contains(member.CsType))
        {
            return "int";
        }

        return member.CsType;
    }

    public static bool BagTypesAgree(Member member, GenerationContext context)
    {
        string read = ContentBagType(member);
        string recorded = ContentRecordedType(member, context);
        if (read == recorded)
        {
            return true;
        }

        if (recorded == "int" && context.Enums.Contains(read))
        {
            return true;
        }

        if (read.StartsWith("IList<", StringComparison.Ordinal) &&
            recorded == read.Substring("IList<".Length, read.Length - "IList<".Length - 1) + "[]")
        {
            return true;
        }

        return false;
    }

    public static string CsFallback(string csType, string defaultValue, GenerationContext context)
    {
        string kind = CsKind(csType, context);
        if (kind == "list")
        {
            if (defaultValue != "")
            {
                Fail(context.Label + ": a list member cannot carry a scalar default");
            }

            return csType == "IList<int>" ? "Array.Empty<int>()"
                : csType == "IList<long>" ? "Array.Empty<long>()"
                : "Array.Empty<string>()";
        }

        if (kind == "enum")
        {
            if (defaultValue == "")
            {
                return "(" + csType + ")0";
            }

            double number = ToolCommon.JsNumber(defaultValue);
            if (!ToolCommon.IsInteger(number))
            {
                Fail(context.Label + ": enum default '" + defaultValue + "' is not an integer");
            }

            return "(" + csType + ")" + FormatJsNumber(number);
        }

        if (kind == "base")
        {
            if (defaultValue != "")
            {
                Fail(context.Label + ": a handle member cannot carry a default");
            }

            return "default!";
        }

        if (csType == "string")
        {
            if (defaultValue == "")
            {
                return "default!";
            }

            return Quote(defaultValue);
        }

        if (csType == "bool")
        {
            if (defaultValue == "")
            {
                return "false";
            }

            if (defaultValue == "true" || defaultValue == "1")
            {
                return "true";
            }

            if (defaultValue == "false" || defaultValue == "0")
            {
                return "false";
            }

            Fail(context.Label + ": bool default '" + defaultValue + "' is not true or false");
        }

        if (defaultValue == "")
        {
            return "default(" + csType + ")";
        }

        double number2 = ToolCommon.JsNumber(defaultValue);
        if (double.IsNaN(number2) || double.IsInfinity(number2))
        {
            Fail(context.Label + ": numeric default '" + defaultValue + "' is not a number");
        }

        return DefaultLiteral(csType, number2);
    }

    private static string FormatJsNumber(double value)
    {
        if (ToolCommon.IsInteger(value))
        {
            return ((long)value).ToString(CultureInfo.InvariantCulture);
        }

        return value.ToString("R", CultureInfo.InvariantCulture);
    }

    private static string DefaultLiteral(string csType, double value)
    {
        string text = FormatJsNumber(value);
        switch (csType)
        {
            case "sbyte": return "(sbyte)" + text;
            case "byte": return "(byte)" + text;
            case "short": return "(short)" + text;
            case "ushort": return "(ushort)" + text;
            case "int": return text;
            case "uint": return text + "u";
            case "long": return text + "L";
            case "ulong": return text + "UL";
            case "float": return text + "f";
            default: return text;
        }
    }

    public static string Sentinel(string csType, GenerationContext context)
    {
        string kind = CsKind(csType, context);
        if (kind == "enum")
        {
            return "(" + csType + ")(-1)";
        }

        return csType switch
        {
            "sbyte" => "sbyte.MinValue",
            "short" => "short.MinValue",
            "int" => "int.MinValue",
            "long" => "long.MinValue",
            "byte" => "byte.MaxValue",
            "ushort" => "ushort.MaxValue",
            "uint" => "uint.MaxValue",
            "ulong" => "ulong.MaxValue",
            "float" => "float.NaN",
            "bool" => "false",
            _ => "default(" + csType + ")",
        };
    }

    public static string CsCast(string csType, string expression, GenerationContext context)
    {
        string kind = CsKind(csType, context);
        if (csType == "bool")
        {
            return "(" + expression + ") != 0";
        }

        if (csType == "float")
        {
            return "BitConverter.Int32BitsToSingle((int)(" + expression + "))";
        }

        if (kind == "enum")
        {
            return "(" + csType + ")(" + expression + ")";
        }

        if (kind == "base")
        {
            return "(" + csType + ")(nint)(" + expression + ")";
        }

        return "(" + csType + ")(" + expression + ")";
    }

    public static string ToLong(string csType, string expression, GenerationContext context)
    {
        string kind = CsKind(csType, context);
        if (csType == "bool")
        {
            return "(" + expression + " ? 1L : 0L)";
        }

        if (csType == "float")
        {
            return "(long)BitConverter.SingleToInt32Bits(" + expression + ")";
        }

        if (kind == "base")
        {
            return "(long)(nint)(" + expression + ")";
        }

        return "(long)(" + expression + ")";
    }

    public static string SetSignature(string csType, GenerationContext context)
    {
        if (csType == "")
        {
            return "kBaseSetVoid";
        }

        string kind = CsKind(csType, context);
        if (kind == "enum")
        {
            return "kBaseSetI32";
        }

        if (kind == "base" || csType == "string" || kind == "list")
        {
            return "kBaseSetPtr";
        }

        return SetSig.TryGetValue(csType, out string? sig) ? sig : "kBaseSetVoid";
    }

    public static string TypeForNative(ParsedPath? path, string csType, GenerationContext context)
    {
        if (path != null)
        {
            if (path.Terminal == "enum")
            {
                if (CsKind(csType, context) != "enum")
                {
                    Fail(context.Label + ": a :enum path needs an enum cs_type, got '" + csType + "'");
                }

                return "kBaseTypeI32";
            }

            if (path.Terminal == "ptr")
            {
                return "kBaseTypePtr";
            }

            Terminal terminal = Terminals[path.Terminal];
            if (!terminal.Cs.Contains(csType) && csType != "" && !Widenings.Contains(path.Terminal + ":" + csType))
            {
                Fail(context.Label + ": path terminal ':" + path.Terminal + "' disagrees with cs_type '" + csType + "'");
            }

            return terminal.Cpp;
        }

        string kind2 = CsKind(csType, context);
        if (kind2 == "base" || kind2 == "list" || csType == "string")
        {
            return "kBaseTypePtr";
        }

        if (!CsTerminals.TryGetValue(csType, out string? terminalName))
        {
            Fail(context.Label + ": native row has no path and no scalar cs_type");
        }

        return Terminals[terminalName].Cpp;
    }

    private const string PlaceholderPattern = "\\{(?:name|field:[a-z][a-z0-9_]*)\\}";

    public static List<TemplatePart> TemplateParts(string template, string label)
    {
        var parts = new List<TemplatePart>();
        int last = 0;
        foreach (Match match in Regex.Matches(template, PlaceholderPattern))
        {
            if (match.Index > last)
            {
                parts.Add(new TemplatePart { Kind = "literal", Text = template.Substring(last, match.Index - last) });
            }

            string inner = match.Value.Substring(1, match.Value.Length - 2);
            if (inner == "name")
            {
                parts.Add(new TemplatePart { Kind = "name" });
            }
            else
            {
                parts.Add(new TemplatePart { Kind = "field", Key = inner.Substring("field:".Length) });
            }

            last = match.Index + match.Value.Length;
        }

        if (last < template.Length)
        {
            parts.Add(new TemplatePart { Kind = "literal", Text = template.Substring(last) });
        }

        if (Regex.IsMatch(Regex.Replace(template, PlaceholderPattern, ""), "[{}]"))
        {
            Fail(label + ": '" + template + "' has an unbalanced or unknown placeholder");
        }

        if (!parts.Any(part => part.Kind != "literal"))
        {
            Fail(label + ": '" + template + "' has no placeholder");
        }

        return parts;
    }

    public static string MemberLabel(Member member)
    {
        return member.BaseName + "." + member.Name + " (members.csv row " + member.Line + ")";
    }
}
