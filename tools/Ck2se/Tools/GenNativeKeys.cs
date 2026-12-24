using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class GenNativeKeys
{
    private sealed class WriterSpec
    {
        public string Shape = "";
        public string Encoding = "";
        public string Cs = "";
        public string Value = "";
        public string Operator = "";
        public string Line = "";
        public string Note = "";
        public string Writer = "";
    }

    private sealed class Family
    {
        public int WriterSlot;
        public int CallSlot;
        public List<KeyValuePair<string, WriterSpec>> Writers = new();
    }

    private sealed class BodyInfo
    {
        public string Body = "";
        public long LineCount;
    }

    private sealed class Derived
    {
        public List<Dictionary<string, string>> Rows = new();
        public int Keys;
    }

    private static readonly string[] Columns =
    {
        "entity", "base", "member", "script", "token_id", "kind", "shape", "encoding", "cs_type",
        "writer", "writer_slot", "call", "call_slot", "value_field", "operator_field", "status",
        "witness", "locator", "exemption", "note",
    };

    private static readonly HashSet<string> Shapes = new(StringComparer.Ordinal) { "zero-arg", "numeric", "yes-no", "name" };
    private static readonly HashSet<string> Encodings = new(StringComparer.Ordinal) { "int", "int-or-name", "byte-pair", "string", "value-object" };
    private static readonly HashSet<string> Kinds = new(StringComparer.Ordinal) { "predicate", "command" };
    private static readonly HashSet<string> Statuses = new(StringComparer.Ordinal) { "proved", "inferred" };
    private static readonly HashSet<string> Exemptions = new(StringComparer.Ordinal)
    {
        "block-shaped", "no-vtable", "ambiguous", "unread-writer", "unrecorded-side",
        "entity-unread", "not-an-arm",
    };

    private static readonly List<KeyValuePair<string, Family>> Families = BuildFamilies();

    private static readonly Dictionary<string, string> SideOfDispatch = new(StringComparer.Ordinal)
    {
        ["trigger_switch"] = "predicate",
        ["both"] = "predicate",
        ["effect_switch"] = "command",
    };

    private static List<KeyValuePair<string, Family>> BuildFamilies()
    {
        var predicateWriters = new List<KeyValuePair<string, WriterSpec>>
        {
            new("0x140acd580", new WriterSpec
            {
                Shape = "numeric", Encoding = "int-or-name", Cs = "int", Value = "0x60", Operator = "0x88", Line = "L12-L29",
                Note = "the writer stores the value at +0x60 or the name at +0x68, and the operator goes to +0x88",
            }),
            new("0x140acd830", new WriterSpec
            {
                Shape = "yes-no", Encoding = "byte-pair", Cs = "bool", Value = "0x60", Operator = "0", Line = "L10-L13",
                Note = "value at +0x60 and the given byte at +0x61",
            }),
            new("0x140acf0c0", new WriterSpec
            {
                Shape = "yes-no", Encoding = "byte-pair", Cs = "bool", Value = "0x60", Operator = "0", Line = "L9-L10",
                Note = "value at +0x60 and the given byte at +0x61, the same two stores as 0x140ACD830",
            }),
            new("0x140556040", new WriterSpec
            {
                Shape = "name", Encoding = "value-object", Cs = "definition", Value = "0x60", Operator = "0", Line = "L8",
                Note = "the value object is built from the definition token",
            }),
            new("0x140569400", new WriterSpec
            {
                Shape = "name", Encoding = "value-object", Cs = "definition", Value = "0x60", Operator = "0", Line = "L94",
                Note = "the flag family resolves the flag and builds the same value object at +0x60",
            }),
            new("0x1405571d0", new WriterSpec
            {
                Shape = "name", Encoding = "string", Cs = "string", Value = "0x60", Operator = "0", Line = "L13",
                Note = "the name is copied into +0x60",
            }),
        };
        var commandWriters = new List<KeyValuePair<string, WriterSpec>>
        {
            new("0x140556040", new WriterSpec
            {
                Shape = "name", Encoding = "value-object", Cs = "definition", Value = "0x60", Operator = "0", Line = "L8",
                Note = "the value object is built from the definition token",
            }),
            new("0x140569400", new WriterSpec
            {
                Shape = "name", Encoding = "value-object", Cs = "definition", Value = "0x60", Operator = "0", Line = "L94",
                Note = "the flag family resolves the flag and builds the same value object at +0x60",
            }),
            new("0x140555fc0", new WriterSpec
            {
                Shape = "yes-no", Encoding = "int", Cs = "bool", Value = "0x60", Operator = "0", Line = "L8",
                Note = "one byte at +0x60 and no given byte, so an explicit yes and no argument store the same value",
            }),
            new("0x140554ed0", new WriterSpec
            {
                Shape = "numeric", Encoding = "int-or-name", Cs = "int", Value = "0x60", Operator = "0", Line = "L12-L28",
                Note = "the writer takes an int at +0x60 or a name at +0x68 and the census does not separate them, so the row is the int form",
            }),
            new("0x1405571d0", new WriterSpec
            {
                Shape = "name", Encoding = "string", Cs = "string", Value = "0x60", Operator = "0", Line = "L13",
                Note = "the name is copied into +0x60",
            }),
        };
        return new List<KeyValuePair<string, Family>>
        {
            new("predicate", new Family { WriterSlot = 8, CallSlot = 6, Writers = predicateWriters }),
            new("command", new Family { WriterSlot = 7, CallSlot = 12, Writers = commandWriters }),
        };
    }

    [DoesNotReturn]
    private static void Fail(string message)
    {
        throw new ToolException("gen-native-keys: " + message);
    }

    private static List<Dictionary<string, string>> ParseCsv(string root, string source, string label)
    {
        if (!File.Exists(source))
        {
            Fail("missing " + label + " (" + Path.GetRelativePath(root, source) + "): run the miner first");
        }

        string text = ToolCommon.ReadText(source);
        var rows = new List<List<string>>();
        var lines = new List<int>();
        var row = new List<string>();
        var field = new StringBuilder();
        bool quoted = false;
        int line = 1;
        int rowLine = 1;
        void PushRow()
        {
            row.Add(field.ToString());
            field.Clear();
            if (row.Any(value => value.Trim() != ""))
            {
                rows.Add(row.ToList());
                lines.Add(rowLine);
            }

            row.Clear();
        }

        for (int i = 0; i < text.Length; i += 1)
        {
            char c = text[i];
            if (quoted)
            {
                if (c == '"')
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
                    if (c == '\n')
                    {
                        line += 1;
                    }

                    field.Append(c);
                }

                continue;
            }

            if (c == '"')
            {
                quoted = true;
                continue;
            }

            if (c == ',')
            {
                row.Add(field.ToString());
                field.Clear();
                continue;
            }

            if (c == '\n')
            {
                PushRow();
                line += 1;
                rowLine = line;
                continue;
            }

            if (c == '\r')
            {
                continue;
            }

            field.Append(c);
        }

        if (field.Length > 0 || row.Count > 0)
        {
            PushRow();
        }

        if (quoted)
        {
            Fail(label + ": unterminated quoted field");
        }

        if (rows.Count == 0)
        {
            Fail(label + " has no header row");
        }

        List<string> header = rows[0];
        rows.RemoveAt(0);
        lines.RemoveAt(0);
        return rows.Select((values, index) =>
        {
            var record = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                ["#line"] = lines[index].ToString(),
            };
            for (int column = 0; column < header.Count; column += 1)
            {
                record[header[column].Trim()] = column < values.Count ? values[column] : "";
            }

            return record;
        }).ToList();
    }

    private static string Text(Dictionary<string, string> row, string column)
    {
        return row.TryGetValue(column, out string? value) ? value.Trim() : "";
    }

    private static string Hex(string value)
    {
        return "0x" + Regex.Replace(value, "^0x", "", RegexOptions.IgnoreCase).ToUpperInvariant();
    }

    private static void ValidateFamily(string kind, string writer, WriterSpec spec)
    {
        if (!Shapes.Contains(spec.Shape))
        {
            Fail("writer " + writer + " (" + kind + "): unknown shape '" + spec.Shape + "'");
        }

        if (!Encodings.Contains(spec.Encoding))
        {
            Fail("writer " + writer + " (" + kind + "): unknown encoding '" + spec.Encoding + "'");
        }

        if (spec.Cs != "int" && spec.Cs != "bool" && spec.Cs != "string" && spec.Cs != "definition")
        {
            Fail("writer " + writer + " (" + kind + "): unknown argument type '" + spec.Cs + "'");
        }
    }

    private static Dictionary<string, BodyInfo> LoadBodies(string root)
    {
        string bodiesPath = Path.Combine(root, "ck2net", "gen", "census", "writer-bodies.csv");
        var map = new Dictionary<string, BodyInfo>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in ParseCsv(root, bodiesPath, "ck2net/gen/census/writer-bodies.csv"))
        {
            string writer = Text(row, "writer").ToLowerInvariant();
            string body = Text(row, "body");
            double lineCountValue = ToolCommon.JsNumber(Text(row, "line_count"));
            if (!Regex.IsMatch(writer, "^0x[0-9a-f]+$"))
            {
                Fail("writer-bodies.csv row " + row["#line"] + ": writer '" + writer + "' is not a hex address");
            }

            if (body == "")
            {
                Fail("writer-bodies.csv row " + row["#line"] + ": empty body locator");
            }

            if (!ToolCommon.IsInteger(lineCountValue) || lineCountValue <= 0)
            {
                Fail("writer-bodies.csv row " + row["#line"] + ": line_count is not a positive integer");
            }

            if (map.ContainsKey(writer))
            {
                Fail("writer-bodies.csv row " + row["#line"] + ": duplicate writer '" + writer + "'");
            }

            map[writer] = new BodyInfo { Body = body, LineCount = (long)lineCountValue };
        }

        return map;
    }

    private static string WriterLocator(Dictionary<string, BodyInfo> bodies, string writerKey, string line)
    {
        if (!bodies.TryGetValue(writerKey.ToLowerInvariant(), out BodyInfo? entry))
        {
            Fail("writer " + writerKey + " has no row in ck2net/gen/census/writer-bodies.csv; the census and the manifest disagree");
        }

        return entry.Body + "#" + line;
    }

    private static Dictionary<string, string> MakeRow(
        string entity, string baseName, string member, string script, string tokenId, string kind,
        WriterSpec spec, string csType, string writer, int writerSlot, string call, int callSlot,
        string status, string witness, string locator, string exemption, string note)
    {
        return new Dictionary<string, string>(StringComparer.Ordinal)
        {
            ["entity"] = entity,
            ["base"] = baseName,
            ["member"] = member,
            ["script"] = script,
            ["token_id"] = tokenId,
            ["kind"] = kind,
            ["shape"] = spec.Shape,
            ["encoding"] = spec.Encoding,
            ["cs_type"] = csType,
            ["writer"] = writer,
            ["writer_slot"] = writerSlot.ToString(),
            ["call"] = call,
            ["call_slot"] = callSlot.ToString(),
            ["value_field"] = spec.Value,
            ["operator_field"] = spec.Operator,
            ["status"] = status,
            ["witness"] = witness,
            ["locator"] = locator,
            ["exemption"] = exemption,
            ["note"] = note,
        };
    }

    private static Derived Derive(string root, Dictionary<string, BodyInfo> bodies)
    {
        string dispatchPath = Path.Combine(root, "ck2net", "gen", "census", "key-dispatch.csv");
        string vtablePath = Path.Combine(root, "ck2net", "gen", "census", "vtable-classes.csv");
        string tokensPath = Path.Combine(root, "ck2net", "gen", "census", "key-token-map.csv");
        string manifestDir = Path.Combine(root, "ck2net", "gen", "base");
        string membersPath = Path.Combine(manifestDir, "members.csv");
        string basesPath = Path.Combine(manifestDir, "bases.csv");

        List<Dictionary<string, string>> dispatch = ParseCsv(root, dispatchPath, "ck2net/gen/census/key-dispatch.csv");
        List<Dictionary<string, string>> vtables = ParseCsv(root, vtablePath, "ck2net/gen/census/vtable-classes.csv");
        List<Dictionary<string, string>> tokens = ParseCsv(root, tokensPath, "ck2net/gen/census/key-token-map.csv");
        List<Dictionary<string, string>> members = ParseCsv(root, membersPath, "ck2net/gen/base/members.csv");
        List<Dictionary<string, string>> bases = ParseCsv(root, basesPath, "ck2net/gen/base/bases.csv");
        if (dispatch.Count == 0)
        {
            Fail("ck2net/gen/census/key-dispatch.csv has no data rows");
        }

        foreach (KeyValuePair<string, Family> kindPair in Families)
        {
            foreach (KeyValuePair<string, WriterSpec> writerPair in kindPair.Value.Writers)
            {
                writerPair.Value.Writer = writerPair.Key;
                ValidateFamily(kindPair.Key, writerPair.Key, writerPair.Value);
            }
        }

        var vtablesOfCtor = new Dictionary<string, HashSet<string>>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in vtables)
        {
            string vtable = Text(row, "vtable");
            foreach (string rawCtor in Text(row, "storing_ctor_functions").Split('|').Select(part => part.Trim()).Where(part => part != ""))
            {
                string key = rawCtor.ToUpperInvariant();
                if (!vtablesOfCtor.TryGetValue(key, out HashSet<string>? set))
                {
                    set = new HashSet<string>(StringComparer.Ordinal);
                    vtablesOfCtor[key] = set;
                }

                set.Add(vtable);
            }
        }

        var bodyAt = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in vtables)
        {
            string entry = Text(row, "method_entry");
            if (entry == "")
            {
                continue;
            }

            bodyAt[Text(row, "vtable") + "\0" + Text(row, "slot")] = entry;
        }

        var tokenOf = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in tokens)
        {
            tokenOf[Text(row, "key")] = Text(row, "token_id");
        }

        var baseOfEntity = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in bases)
        {
            string entity = Text(row, "entity");
            if (entity != "" && entity != "-")
            {
                baseOfEntity[entity] = Text(row, "base");
            }
        }

        var scopeOf = new Dictionary<string, Dictionary<string, (string Base, string Member)>>(StringComparer.Ordinal);
        var scopeOrder = new Dictionary<string, List<string>>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in members)
        {
            string script = Text(row, "script");
            string entity = Text(row, "entity");
            if (script == "" || Text(row, "status") == "exempt")
            {
                continue;
            }

            string source = Text(row, "source");
            if (source != "runtime" && source != "link" && source != "shared")
            {
                continue;
            }

            if (entity == "" || entity == "-")
            {
                continue;
            }

            if (!scopeOf.TryGetValue(script, out Dictionary<string, (string Base, string Member)>? byEntity))
            {
                byEntity = new Dictionary<string, (string Base, string Member)>(StringComparer.Ordinal);
                scopeOf[script] = byEntity;
                scopeOrder[script] = new List<string>();
            }

            string baseName = Text(row, "base");
            string member = Text(row, "member");
            if (baseName == "" || member == "")
            {
                Fail("ck2net/gen/base/members.csv row " + row["#line"] + ": " + entity + "/" + script +
                     " names an entity but no base/member, so no clause member can be derived");
            }

            if (byEntity.TryGetValue(entity, out (string Base, string Member) previous) &&
                (previous.Base != baseName || previous.Member != member))
            {
                Fail("ck2net/gen/base/members.csv rows for " + entity + "/" + script + " disagree on " +
                     previous.Base + "." + previous.Member + " and " + baseName + "." + member);
            }

            if (!byEntity.ContainsKey(entity))
            {
                scopeOrder[script].Add(entity);
            }

            byEntity[entity] = (baseName, member);
        }

        var rows = new List<Dictionary<string, string>>();
        var keyed = new HashSet<string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in dispatch)
        {
            if (!SideOfDispatch.TryGetValue(Text(row, "dispatch"), out string? kind))
            {
                continue;
            }

            Family family = Families.First(pair => pair.Key == kind).Value;
            string script = Text(row, "key");
            string ctor = Text(row, "stub_ctor").ToUpperInvariant();
            HashSet<string>? vtablesForArm = ctor == "" ? null : (vtablesOfCtor.TryGetValue(ctor, out HashSet<string>? set) ? set : null);
            if (vtablesForArm == null || vtablesForArm.Count != 1)
            {
                continue;
            }

            string vtable = vtablesForArm.First();
            if (!bodyAt.TryGetValue(vtable + "\0" + family.WriterSlot, out string? writer))
            {
                continue;
            }

            WriterSpec? spec = family.Writers.FirstOrDefault(pair => pair.Key == writer.ToLowerInvariant()).Value;
            if (spec == null)
            {
                continue;
            }

            if (!bodyAt.TryGetValue(vtable + "\0" + family.CallSlot, out string? call))
            {
                Fail(script + " (" + kind + "): the class " + vtable + " has no slot-" + family.CallSlot +
                     " body, so the row has no call; the census is incomplete");
            }

            if (!tokenOf.TryGetValue(script, out string? token))
            {
                Fail("key '" + script + "' has no row in ck2net/gen/census/key-token-map.csv");
            }

            if (token != Text(row, "token_id"))
            {
                Fail("key '" + script + "' has token_id " + Text(row, "token_id") +
                     " in key-dispatch.csv but " + token + " in key-token-map.csv");
            }

            string keyedKey = kind + "\0" + script;
            if (keyed.Contains(keyedKey))
            {
                Fail("key '" + script + "' resolves to two " + kind + " arms; the census must keep one");
            }

            keyed.Add(keyedKey);

            string csType = spec.Cs == "definition"
                ? (baseOfEntity.TryGetValue(script, out string? mapped) ? mapped : "string")
                : spec.Cs;
            string locator = WriterLocator(bodies, spec.Writer, spec.Line);

            if (!scopeOf.TryGetValue(script, out Dictionary<string, (string Base, string Member)>? scopes) || scopes.Count == 0)
            {
                rows.Add(MakeRow("-", "", "", script, token, kind, spec, csType,
                    Hex(writer!), family.WriterSlot, Hex(call), family.CallSlot, "inferred", Hex(call), locator,
                    "entity-unread",
                    "the shape is proved and the scope class is not read; one " +
                    (kind == "predicate" ? "Evaluate" : "Execute") + " body read resolves the entity"));
                continue;
            }

            foreach (string entity in scopeOrder[script].OrderBy(entity => entity, StringComparer.Ordinal))
            {
                (string Base, string Member) scope = scopes[entity];
                rows.Add(MakeRow(entity, scope.Base, scope.Member + "Is", script, token, kind, spec, csType,
                    Hex(writer!), family.WriterSlot, Hex(call), family.CallSlot, "proved", Hex(call), locator,
                    "", spec.Note));
            }
        }

        rows = rows.OrderBy(row => row["script"], StringComparer.Ordinal)
            .ThenBy(row => row["kind"], StringComparer.Ordinal)
            .ThenBy(row => row["entity"], StringComparer.Ordinal)
            .ToList();
        return new Derived { Rows = rows, Keys = keyed.Count };
    }

    private static string Cell(string value)
    {
        if (!Regex.IsMatch(value, "[\",\\r\\n]"))
        {
            return value;
        }

        return "\"" + value.Replace("\"", "\"\"") + "\"";
    }

    private static string Render(List<Dictionary<string, string>> rows)
    {
        var lines = new List<string> { string.Join(",", Columns) };
        foreach (Dictionary<string, string> row in rows)
        {
            lines.Add(string.Join(",", Columns.Select(column => Cell(row.TryGetValue(column, out string? value) ? value : ""))));
        }

        return string.Join("\n", lines) + "\n";
    }

    private static string Summarize(List<Dictionary<string, string>> rows)
    {
        List<string> keys = rows.Select(row => row["script"]).Distinct(StringComparer.Ordinal).ToList();
        int doubleEntity = keys.Count(key => rows.Count(row => row["script"] == key) > 1);
        int unread = rows.Count(row => row["exemption"] == "entity-unread");
        int predicate = rows.Count(row => row["kind"] == "predicate");
        int command = rows.Count - predicate;
        string multi = doubleEntity > 0 ? ", " + doubleEntity + " keys on more than one entity" : "";
        return rows.Count + " rows: " + keys.Count + " keys (" + predicate + " predicate, " + command +
               " command)" + multi + ", " + unread + " entity-unread";
    }

    private static Dictionary<string, long> LineCounts(Dictionary<string, BodyInfo> bodies)
    {
        var lines = new Dictionary<string, long>(StringComparer.Ordinal);
        foreach (BodyInfo entry in bodies.Values)
        {
            lines[entry.Body] = entry.LineCount;
        }

        return lines;
    }

    private static string? LocatorFails(string locator, Dictionary<string, long> lines)
    {
        Match match = Regex.Match(locator, "^(?:artifact:)?([^\\s#]+)#L([0-9]+)(?:-L([0-9]+))?$");
        if (!match.Success)
        {
            return "is not <path>#L<n>[-L<m>]";
        }

        long last = (long)ToolCommon.JsNumber(match.Groups[3].Success ? match.Groups[3].Value : match.Groups[2].Value);
        if (!lines.TryGetValue(match.Groups[1].Value, out long lineCount))
        {
            return "names a body absent from writer-bodies.csv (" + match.Groups[1].Value + ")";
        }

        if (last > lineCount)
        {
            return "names line " + last + " of " + match.Groups[1].Value + ", which has " + lineCount + " lines";
        }

        return null;
    }

    private static bool Coverage(string root, Dictionary<string, BodyInfo> bodies, Derived derived)
    {
        string manifestDir = Path.Combine(root, "ck2net", "gen", "base");
        string outPath = Path.Combine(manifestDir, "native-keys.csv");
        string dispatchPath = Path.Combine(root, "ck2net", "gen", "census", "key-dispatch.csv");
        string membersPath = Path.Combine(manifestDir, "members.csv");
        string exemptionsPath = Path.Combine(manifestDir, "exemptions.csv");
        string vtablePath = Path.Combine(root, "ck2net", "gen", "census", "vtable-classes.csv");
        string ck2alPath = Path.Combine(root, "ck2al", "gen", "out", "ck2al-manifest.csv");

        if (!File.Exists(outPath))
        {
            Fail("missing ck2net/gen/base/native-keys.csv: run " + ToolCommon.CommandLine("gen-native-keys"));
        }

        List<Dictionary<string, string>> committed = ParseCsv(root, outPath, "ck2net/gen/base/native-keys.csv");
        var failures = new List<string>();
        string[] header = ToolCommon.ReadText(outPath).Split('\n')[0].Split(',');
        for (int index = 0; index < Columns.Length; index += 1)
        {
            string name = Columns[index];
            if ((index < header.Length ? header[index] : "") != name)
            {
                failures.Add("ck2net/gen/base/native-keys.csv: column " + (index + 1) + " is '" +
                             (index < header.Length ? header[index] : "") + "', expected '" + name + "'");
                break;
            }
        }

        if (failures.Count > 0)
        {
            foreach (string failure in failures)
            {
                Console.Error.WriteLine(failure);
            }

            return false;
        }

        string Where(Dictionary<string, string> row)
        {
            return "ck2net/gen/base/native-keys.csv row " + row["#line"] + " (" +
                   Text(row, "kind") + " " + Text(row, "script") + " on '" + Text(row, "entity") + "')";
        }

        var state = new HashSet<string>(StringComparer.Ordinal);
        var exemptMembers = new HashSet<string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in ParseCsv(root, membersPath, "ck2net/gen/base/members.csv"))
        {
            string script = Text(row, "script");
            if (script == "")
            {
                continue;
            }

            if (Text(row, "status") == "exempt")
            {
                exemptMembers.Add(script);
                continue;
            }

            string source = Text(row, "source");
            if (Text(row, "member") != "" && (source == "runtime" || source == "link" || source == "shared"))
            {
                state.Add(script);
            }
        }

        var exemptQueue = new HashSet<string>(StringComparer.Ordinal);
        if (File.Exists(exemptionsPath))
        {
            foreach (Dictionary<string, string> row in ParseCsv(root, exemptionsPath, "ck2net/gen/base/exemptions.csv"))
            {
                if (Text(row, "source") == "runtime")
                {
                    exemptQueue.Add(Text(row, "key"));
                }
            }
        }

        var nativeKeys = new HashSet<string>(committed.Select(row => Text(row, "script")), StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in ParseCsv(root, dispatchPath, "ck2net/gen/census/key-dispatch.csv"))
        {
            string key = Text(row, "key");
            if (key == "")
            {
                continue;
            }

            if (state.Contains(key) || nativeKeys.Contains(key) || exemptMembers.Contains(key) || exemptQueue.Contains(key))
            {
                continue;
            }

            failures.Add("key '" + key + "' has no state member, native row or exemption");
        }

        var derivedKey = new Dictionary<string, (string Script, string Kind, List<string> Entities)>(StringComparer.Ordinal);
        var derivedOrder = new List<string>();
        foreach (Dictionary<string, string> row in derived.Rows)
        {
            string key = row["kind"] + "\0" + row["script"];
            if (!derivedKey.ContainsKey(key))
            {
                derivedKey[key] = (row["script"], row["kind"], new List<string>());
                derivedOrder.Add(key);
            }

            derivedKey[key].Entities.Add(row["entity"]);
        }

        var committedKey = new Dictionary<string, List<Dictionary<string, string>>>(StringComparer.Ordinal);
        var committedOrder = new List<string>();
        foreach (Dictionary<string, string> row in committed)
        {
            string key = Text(row, "kind") + "\0" + Text(row, "script");
            if (!committedKey.TryGetValue(key, out List<Dictionary<string, string>>? list))
            {
                list = new List<Dictionary<string, string>>();
                committedKey[key] = list;
                committedOrder.Add(key);
            }

            list.Add(row);
        }

        foreach (string key in derivedOrder)
        {
            if (!committedKey.ContainsKey(key))
            {
                (string script, string kind, _) = derivedKey[key];
                failures.Add("key '" + script + "' (" + kind + ") has a proved shape in the census but no native-keys.csv row");
            }
        }

        foreach (string key in committedOrder)
        {
            if (!derivedKey.ContainsKey(key))
            {
                failures.Add(Where(committedKey[key][0]) + ": the census derives no row for this key; regenerate or fix the census");
            }
        }

        var seen = new HashSet<string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in committed)
        {
            string kind = Text(row, "kind");
            if (!Kinds.Contains(kind))
            {
                failures.Add(Where(row) + ": kind is not predicate or command");
            }

            string shape = Text(row, "shape");
            string encoding = Text(row, "encoding");
            if (!Shapes.Contains(shape))
            {
                failures.Add(Where(row) + ": shape '" + shape + "' is not in the closed set");
            }

            if (!Encodings.Contains(encoding))
            {
                failures.Add(Where(row) + ": encoding '" + encoding + "' is not in the closed set");
            }

            if (Text(row, "writer") == "")
            {
                failures.Add(Where(row) + ": empty writer");
            }

            if (Text(row, "call") == "")
            {
                failures.Add(Where(row) + ": empty call");
            }

            if (shape != "zero-arg" && Text(row, "cs_type") == "")
            {
                failures.Add(Where(row) + ": empty cs_type");
            }

            if (kind == "predicate" && Text(row, "writer_slot") != "8")
            {
                failures.Add(Where(row) + ": writer_slot is not 8");
            }

            if (kind == "command" && Text(row, "writer_slot") != "7")
            {
                failures.Add(Where(row) + ": writer_slot is not 7");
            }

            if (kind == "predicate" && Text(row, "call_slot") != "6")
            {
                failures.Add(Where(row) + ": call_slot is not 6");
            }

            if (kind == "command" && Text(row, "call_slot") != "12")
            {
                failures.Add(Where(row) + ": call_slot is not 12");
            }

            if (!Statuses.Contains(Text(row, "status")))
            {
                failures.Add(Where(row) + ": status '" + Text(row, "status") + "' is not proved or inferred");
            }

            string identity = Text(row, "script") + "\0" + Text(row, "entity");
            if (!seen.Add(identity))
            {
                failures.Add(Where(row) + ": a second row for this script and entity");
            }
        }

        foreach (Dictionary<string, string> row in committed)
        {
            string entity = Text(row, "entity");
            string exemption = Text(row, "exemption");
            string status = Text(row, "status");
            if (entity == "-" || entity == "")
            {
                if (exemption != "entity-unread")
                {
                    failures.Add(Where(row) + ": entity=- without exemption=entity-unread");
                }

                if (status != "inferred")
                {
                    failures.Add(Where(row) + ": entity=- must be status=inferred");
                }
            }

            if (exemption == "entity-unread" && status != "inferred")
            {
                failures.Add(Where(row) + ": an entity-unread row may not be status=proved");
            }
        }

        foreach (Dictionary<string, string> row in committed)
        {
            string exemption = Text(row, "exemption");
            if (exemption == "")
            {
                continue;
            }

            if (!Exemptions.Contains(exemption))
            {
                failures.Add(Where(row) + ": exemption '" + exemption + "' is not a section 5 code");
            }

            if (Text(row, "note") == "")
            {
                failures.Add(Where(row) + ": an exempt row needs a note");
            }

            if (Text(row, "locator") == "")
            {
                failures.Add(Where(row) + ": an exempt row needs a locator");
            }

            if (exemption != "entity-unread")
            {
                failures.Add(Where(row) + ": an emitted row may only carry entity-unread, not '" + exemption + "'");
            }
        }

        var known = new HashSet<string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in ParseCsv(root, ck2alPath, "ck2al manifest"))
        {
            string entry = Text(row, "entry");
            if (entry != "")
            {
                known.Add(entry.ToUpperInvariant());
            }
        }

        foreach (Dictionary<string, string> row in ParseCsv(root, vtablePath, "ck2net/gen/census/vtable-classes.csv"))
        {
            string entry = Text(row, "method_entry");
            if (entry != "")
            {
                known.Add(entry.ToUpperInvariant());
            }
        }

        Dictionary<string, long> lines = LineCounts(bodies);
        foreach (Dictionary<string, string> row in committed)
        {
            foreach (string column in new[] { "writer", "call", "witness" })
            {
                string value = Text(row, column);
                if (value == "")
                {
                    continue;
                }

                if (!known.Contains(value.ToUpperInvariant()))
                {
                    failures.Add(Where(row) + ": " + column + " " + value +
                                 " does not resolve in the ck2al manifest or ck2net/gen/census/vtable-classes.csv");
                }
            }

            string locator = Text(row, "locator");
            if (locator == "")
            {
                continue;
            }

            string? problem = LocatorFails(locator, lines);
            if (problem != null)
            {
                failures.Add(Where(row) + ": locator '" + locator + "' " + problem);
            }
        }

        Console.WriteLine("native-key coverage: 5 rules, " + derivedKey.Count + " census keys, " +
                          committed.Count + " rows, " + failures.Count + " failures");
        if (failures.Count > 0)
        {
            foreach (string failure in failures)
            {
                Console.Error.WriteLine(failure);
            }

            return false;
        }

        return true;
    }

    public static int Run(string root, string[] flags)
    {
        string manifestDir = Path.Combine(root, "ck2net", "gen", "base");
        string outPath = Path.Combine(manifestDir, "native-keys.csv");
        bool check = flags.Contains("--check");
        bool coverageFlag = flags.Contains("--coverage");
        Dictionary<string, BodyInfo> bodies = LoadBodies(root);
        Derived derived = Derive(root, bodies);
        string generated = Render(derived.Rows);

        if (check)
        {
            if (coverageFlag && !Coverage(root, bodies, derived))
            {
                return 1;
            }

            if (!File.Exists(outPath))
            {
                Fail("missing ck2net/gen/base/native-keys.csv: run " + ToolCommon.CommandLine("gen-native-keys"));
            }

            string committed = ToolCommon.ReadText(outPath);
            if (committed != generated)
            {
                List<Dictionary<string, string>> committedRows = ParseCsv(root, outPath, "ck2net/gen/base/native-keys.csv");
                var generatedRows = derived.Rows.ToDictionary(
                    row => row["kind"] + "\0" + row["script"] + "\0" + row["entity"],
                    StringComparer.Ordinal);
                var committedKeys = new Dictionary<string, Dictionary<string, string>>(StringComparer.Ordinal);
                foreach (Dictionary<string, string> row in committedRows)
                {
                    committedKeys[Text(row, "kind") + "\0" + Text(row, "script") + "\0" + Text(row, "entity")] = row;
                }

                foreach (KeyValuePair<string, Dictionary<string, string>> pair in generatedRows)
                {
                    if (!committedKeys.ContainsKey(pair.Key))
                    {
                        Console.Error.WriteLine("missing row " + pair.Value["kind"] + " " + pair.Value["script"] + " on '" + pair.Value["entity"] + "'");
                    }
                }

                foreach (KeyValuePair<string, Dictionary<string, string>> pair in committedKeys)
                {
                    if (!generatedRows.ContainsKey(pair.Key))
                    {
                        Dictionary<string, string> row = pair.Value;
                        Console.Error.WriteLine("unexpected row " + Text(row, "kind") + " " + Text(row, "script") +
                                                " on '" + Text(row, "entity") + "' (row " + row["#line"] + ")");
                    }
                }

                Fail("ck2net/gen/base/native-keys.csv does not match the census; run: " + ToolCommon.CommandLine("gen-native-keys"));
            }

            Console.WriteLine("native-keys.csv matches the census (" + Summarize(derived.Rows) + ")");
            return 0;
        }

        Directory.CreateDirectory(manifestDir);
        ToolCommon.WriteText(outPath, generated);
        Console.WriteLine("wrote " + Path.GetRelativePath(root, outPath) + " (" + Summarize(derived.Rows) + ")");
        if (coverageFlag && !Coverage(root, bodies, derived))
        {
            return 1;
        }

        return 0;
    }
}
