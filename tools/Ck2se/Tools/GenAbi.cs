using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class GenAbi
{
    private static readonly string GeneratedHead = "// GENERATED FILE - do not edit. Regenerate with: " + ToolCommon.CommandLine("gen-abi");
    private const string MarkStart = "<!-- gen-abi:entries:start -->";
    private const string MarkEnd = "<!-- gen-abi:entries:end -->";
    private const string PipelineDocs = "docs/ck2net.md";
    private const string HttpDocs = "docs/ck2net-http.md";
    private static readonly Regex RouteDocs = new(
        @"^(?:GET|POST|PUT|DELETE|PATCH) /\S+$", RegexOptions.CultureInvariant);

    private static readonly string[] Columns =
    {
        "index", "word", "name", "native_typedef", "native_signature", "managed_signature",
        "return", "version", "contract", "docs",
    };

    private sealed class CsvRecord
    {
        public CsvRecord(string[] values, int line)
        {
            Values = values;
            Line = line;
        }

        public string[] Values { get; }
        public int Line { get; }
    }

    private sealed class ManifestRow
    {
        public int Line;
        public long Index;
        public long Word;
        public string Name = "";
        public string NativeTypedef = "";
        public string NativeSignature = "";
        public string ManagedSignature = "";
        public string Returns = "";
        public long Version;
        public string Contract = "";
        public string Docs = "";
    }

    private sealed class Manifest
    {
        public List<ManifestRow> Rows = new();
        public long Version;
        public List<KeyValuePair<string, string>> Typedefs = new();
        public string Digest = "";
    }

    private sealed class Output
    {
        public string Path = "";
        public string Content = "";
    }

    private sealed class Mismatch
    {
        public string Text = "";
        public bool Named;
    }

    private sealed class Student
    {
        public string Name = "";
        public string Signature = "";
        public string Returns = "";
        public List<string> Params = new();
    }

    private sealed class ManagedStubs
    {
        public List<(ManifestRow Row, string Stub)> Calls = new();
        public List<Student> Stubs = new();
    }

    private sealed class StubState
    {
        public Dictionary<string, string> BySignature = new(StringComparer.Ordinal);
        public List<Student> Stubs = new();
    }

    private static void Fail(string message)
    {
        throw new ToolException("gen-abi: " + message);
    }

    private static List<CsvRecord> ParseCsv(string text)
    {
        var rows = new List<CsvRecord>();
        var row = new List<string>();
        var field = new StringBuilder();
        bool quoted = false;
        int line = 1;
        int rowLine = 1;
        void PushRow()
        {
            row.Add(field.ToString());
            field.Clear();
            if (row.Any(value => value != ""))
            {
                rows.Add(new CsvRecord(row.ToArray(), rowLine));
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

        return rows;
    }

    private static Manifest LoadRows(string root, string csvPath)
    {
        if (!File.Exists(csvPath))
        {
            Fail("missing ck2net/gen/abi.csv");
        }

        // Normalise line endings so a CRLF working copy on Windows hashes the same as the LF checkout.
        string text = ToolCommon.ReadText(csvPath).Replace("\r\n", "\n");
        List<CsvRecord> parsed = ParseCsv(text);
        if (parsed.Count == 0)
        {
            Fail("ck2net/gen/abi.csv is empty");
        }

        string[] header = parsed[0].Values.Select(value => value.Trim()).ToArray();
        if (string.Join(",", header) != string.Join(",", Columns))
        {
            Fail("ck2net/gen/abi.csv header is [" + string.Join(",", header) + "], expected [" +
                 string.Join(",", Columns) + "]");
        }

        var columns = new Dictionary<string, int>(StringComparer.Ordinal);
        for (int index = 0; index < header.Length; index += 1)
        {
            columns[header[index]] = index;
        }

        var rows = new List<ManifestRow>();
        var seenNames = new HashSet<string>(StringComparer.Ordinal);
        long previousVersion = 0;
        long previousIndex = 0;
        foreach (CsvRecord record in parsed.Skip(1))
        {
            string[] values = record.Values;
            int line = record.Line;
            if (values.Length != header.Length)
            {
                Fail($"ck2net/gen/abi.csv line {line}: {values.Length} columns, expected {header.Length}");
            }

            string Get(string column)
            {
                return columns.TryGetValue(column, out int index) && index < values.Length ? values[index] : "";
            }

            string name = Get("name").Trim();
            var row = new ManifestRow
            {
                Line = line,
                Index = (long)ToolCommon.JsNumber(Get("index")),
                Word = (long)ToolCommon.JsNumber(Get("word")),
                Name = name,
                NativeTypedef = Get("native_typedef").Trim(),
                NativeSignature = Get("native_signature").Trim(),
                ManagedSignature = Get("managed_signature").Trim(),
                Returns = Get("return").Trim(),
                Version = (long)ToolCommon.JsNumber(Get("version")),
                Contract = Get("contract").Trim(),
                Docs = Get("docs").Trim(),
            };
            double indexNumber = ToolCommon.JsNumber(Get("index"));
            double wordNumber = ToolCommon.JsNumber(Get("word"));
            double versionNumber = ToolCommon.JsNumber(Get("version"));
            if (!Regex.IsMatch(name, "^[A-Za-z_][A-Za-z0-9_]*$"))
            {
                Fail($"ck2net/gen/abi.csv line {line}: '{name}' is not an identifier");
            }

            if (!seenNames.Add(name))
            {
                Fail($"ck2net/gen/abi.csv line {line}: duplicate entry '{name}'");
            }

            if (!ToolCommon.IsInteger(indexNumber) || indexNumber < 1)
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): index '{Get("index")}' is not a positive integer");
            }

            row.Index = (long)indexNumber;
            if (row.Index < previousIndex)
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): index {row.Index} goes backwards after {previousIndex}");
            }

            previousIndex = row.Index;
            if (!ToolCommon.IsInteger(wordNumber) || wordNumber < 1)
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): word '{Get("word")}' is not a positive integer");
            }

            row.Word = (long)wordNumber;
            if (row.Word != rows.Count + 1)
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): word {row.Word} is out of order, expected {rows.Count + 1}");
            }

            if (!ToolCommon.IsInteger(versionNumber) || versionNumber < 1)
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): version '{Get("version")}' is not a positive integer");
            }

            row.Version = (long)versionNumber;
            if (row.Version < previousVersion)
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): version {row.Version} goes backwards after {previousVersion}");
            }

            previousVersion = row.Version;
            if (row.NativeSignature == "")
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): native_signature is empty");
            }

            if (row.ManagedSignature == "")
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): managed_signature is empty");
            }

            if (row.Returns == "")
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): return is empty");
            }

            if (row.Contract == "")
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): contract is empty");
            }

            if (Regex.IsMatch(row.Contract, "[\\r\\n]"))
            {
                Fail($"ck2net/gen/abi.csv line {line} ({name}): contract is not one line");
            }

            if (rows.Count == 0)
            {
                if (name != "Version" || row.NativeTypedef != "" || row.ManagedSignature != "int")
                {
                    Fail("ck2net/gen/abi.csv row 1 must be the Version word with empty native_typedef and managed_signature int");
                }
            }
            else
            {
                if (row.NativeTypedef == "")
                {
                    Fail($"ck2net/gen/abi.csv line {line} ({name}): no native_typedef for a function word");
                }

                if (!row.ManagedSignature.StartsWith("delegate* unmanaged[Cdecl]<", StringComparison.Ordinal) ||
                    !row.ManagedSignature.EndsWith(">", StringComparison.Ordinal))
                {
                    Fail($"ck2net/gen/abi.csv line {line} ({name}): managed_signature is not a delegate* unmanaged[Cdecl] type");
                }
            }

            rows.Add(row);
        }

        if (rows.Count == 0)
        {
            Fail("ck2net/gen/abi.csv has no rows");
        }

        long version = rows.Max(row => row.Version);
        if (rows[rows.Count - 1].Version != version)
        {
            Fail("ck2net/gen/abi.csv: the last row must carry the highest appended version " + version);
        }

        var typedefs = new List<KeyValuePair<string, string>>();
        var typedefIndex = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (ManifestRow row in rows)
        {
            if (row.NativeTypedef == "")
            {
                continue;
            }

            if (typedefIndex.TryGetValue(row.NativeTypedef, out int existing))
            {
                string previous = typedefs[existing].Value;
                if (previous != "" && previous != row.NativeSignature)
                {
                    Fail($"ck2net/gen/abi.csv line {row.Line} ({row.Name}): native_typedef {row.NativeTypedef} " +
                         $"has two signatures ({previous} and {row.NativeSignature})");
                }

                typedefs[existing] = new KeyValuePair<string, string>(row.NativeTypedef, row.NativeSignature);
            }
            else
            {
                typedefIndex[row.NativeTypedef] = typedefs.Count;
                typedefs.Add(new KeyValuePair<string, string>(row.NativeTypedef, row.NativeSignature));
            }
        }

        return new Manifest
        {
            Rows = rows,
            Version = version,
            Typedefs = typedefs,
            Digest = ToolCommon.Sha256Hex(text),
        };
    }

    private static string BuildCHeader(Manifest manifest)
    {
        List<ManifestRow> rows = manifest.Rows;
        long version = manifest.Version;
        long words = rows.Count;
        long bytes = words * 8;
        var lines = new List<string>();
        lines.Add(GeneratedHead);
        lines.Add("//");
        lines.Add("// Source: ck2net/gen/abi.csv");
        lines.Add($"//   sha256 {manifest.Digest}; {words} table words, ABI version {version}, {bytes} bytes on x64.");
        lines.Add("//");
        lines.Add("// Include inside the owning namespace. The table is append-only: a new entry goes at the");
        lines.Add("// end of abi.csv and never between two existing rows.");
        lines.Add("");
        lines.Add($"constexpr int kAbiTableVersion = {version};");
        lines.Add($"constexpr int kAbiTableWords = {words};");
        lines.Add($"constexpr int kAbiTableBytes = {bytes};");
        lines.Add($"constexpr int kAbiEntryCount = {words - 1};");
        lines.Add("");
        lines.Add("// One typedef per distinct native signature. A new ABI row names its typedef in abi.csv.");
        foreach (KeyValuePair<string, string> typedef in manifest.Typedefs)
        {
            lines.Add($"using {typedef.Key} = {typedef.Value};");
        }

        lines.Add("");
        lines.Add("struct Table {");
        foreach (ManifestRow row in rows)
        {
            if (row.Name == "Version")
            {
                lines.Add("    int Version;");
            }
            else
            {
                lines.Add($"    {row.NativeTypedef} {row.Name};");
            }
        }

        lines.Add("};");
        lines.Add("");
        lines.Add("// 1 when every function word is set: a missing mirror assignment is refused rather than called.");
        lines.Add("inline bool AbiTableComplete(const Table& table) {");
        List<ManifestRow> pointers = rows.Where(row => row.Name != "Version").ToList();
        lines.Add("    return " + string.Join(" &&\n           ", pointers.Select(row => $"table.{row.Name} != nullptr")) + ";");
        lines.Add("}");
        return string.Join("\n", lines) + "\n";
    }

    private static (List<string> Params, string Returns) ManagedParts(ManifestRow row)
    {
        const string prefix = "delegate* unmanaged[Cdecl]<";
        string inner = row.ManagedSignature.Substring(prefix.Length, row.ManagedSignature.Length - prefix.Length - 1);
        string[] parts = inner.Split(',').Select(part => part.Trim()).Where(part => part != "").ToArray();
        if (parts.Length < 1)
        {
            Fail($"ck2net/gen/abi.csv line {row.Line} ({row.Name}): empty managed signature");
        }

        return (parts.Take(parts.Length - 1).ToList(), parts[parts.Length - 1]);
    }

    private static ManagedStubs BuildManagedStubs(List<ManifestRow> rows, string prefix)
    {
        var state = new StubState();
        string StubFor(ManifestRow row)
        {
            string key = row.ManagedSignature;
            if (!state.BySignature.ContainsKey(key))
            {
                string name = $"{prefix}_{state.BySignature.Count}";
                state.BySignature[key] = name;
                (List<string> parameters, string returns) = ManagedParts(row);
                state.Stubs.Add(new Student
                {
                    Name = name,
                    Signature = key,
                    Params = parameters,
                    Returns = returns,
                });
            }

            return state.BySignature[key];
        }

        var calls = new List<(ManifestRow, string)>();
        foreach (ManifestRow row in rows)
        {
            if (row.Name == "Version")
            {
                continue;
            }

            calls.Add((row, StubFor(row)));
        }

        return new ManagedStubs { Calls = calls, Stubs = state.Stubs };
    }

    private static string QualifyType(string type)
    {
        return Regex.Replace(type, "\\bCreateCharacterSpecNative\\b", "Ck2NetRuntime.CreateCharacterSpecNative");
    }

    private static string[] StubBody(Student stub, string? refuseCall)
    {
        string returns = QualifyType(stub.Returns);
        string parameters = string.Join(", ", stub.Params.Select((type, index) => $"{QualifyType(type)} p{index}"));
        string header = "    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]";
        string body;
        if (stub.Returns == "void")
        {
            body = refuseCall != null ? $"{{ {refuseCall} }}" : "{ }";
        }
        else
        {
            string zero = stub.Returns.EndsWith("*", StringComparison.Ordinal) ? "null" : "0";
            body = refuseCall != null ? $"{{ {refuseCall} return {zero}; }}" : $"{{ return {zero}; }}";
        }

        return new[]
        {
            header,
            $"    private static {returns} {stub.Name}({parameters})",
            "    " + body,
        };
    }

    private static string BuildCsTable(Manifest manifest)
    {
        List<ManifestRow> rows = manifest.Rows;
        long words = rows.Count;
        long bytes = words * 8;
        ManagedStubs managed = BuildManagedStubs(rows, "RefuseAbiWord");
        var lines = new List<string>();
        lines.Add(GeneratedHead);
        lines.Add("//");
        lines.Add("// Source: ck2net/gen/abi.csv");
        lines.Add($"//   sha256 {manifest.Digest}; {words} table words, ABI version {manifest.Version}, {bytes} bytes on x64.");
        lines.Add("");
        lines.Add("using System.Runtime.CompilerServices;");
        lines.Add("using System.Runtime.InteropServices;");
        lines.Add("");
        lines.Add("namespace Ck2Net.Api");
        lines.Add("{");
        lines.Add("    internal static unsafe partial class Ck2NetRuntime");
        lines.Add("    {");
        lines.Add($"        internal const int Version = {manifest.Version};");
        lines.Add("");
        lines.Add($"        internal const int TableWords = {words};");
        lines.Add("");
        lines.Add($"        internal const int TableBytes = {bytes};");
        lines.Add("");
        lines.Add($"        internal const int EntryCount = {words - 1};");
        lines.Add("");
        lines.Add("        /// <summary>The host's function table. Append, never insert or reorder.</summary>");
        lines.Add("        [StructLayout(LayoutKind.Sequential)]");
        lines.Add("        internal partial struct Table");
        lines.Add("        {");
        foreach (ManifestRow row in rows)
        {
            lines.Add($"            // {row.Name}: {row.Contract}");
            lines.Add($"            public {row.ManagedSignature} {row.Name};");
        }

        lines.Add("        }");
        lines.Add("");
        lines.Add("        /// <summary>Fills every null table word with a fail-closed stub so no bound table has a null word.</summary>");
        lines.Add("        internal static void FillUnsetTableWords(ref Table table)");
        lines.Add("        {");
        foreach ((ManifestRow row, string stub) in managed.Calls)
        {
            lines.Add($"            if (table.{row.Name} == null)");
            lines.Add($"                table.{row.Name} = &{stub};");
        }

        lines.Add("        }");
        lines.Add("");
        lines.Add("        /// <summary>True when every function word of the table is non-null.</summary>");
        lines.Add("        internal static bool AllWordsFilled(Table table)");
        lines.Add("        {");
        lines.Add("            return " + string.Join(" &&\n                   ", managed.Calls.Select(call => $"table.{call.Row.Name} != null")) + ";");
        lines.Add("        }");
        lines.Add("");
        foreach (Student stub in managed.Stubs)
        {
            lines.AddRange(StubBody(stub, null));
            lines.Add("");
        }

        lines.Add("    }");
        lines.Add("}");
        return string.Join("\n", lines) + "\n";
    }

    private static string BuildImageHost(Manifest manifest)
    {
        var lines = new List<string>();
        lines.Add(GeneratedHead);
        lines.Add("//");
        lines.Add("// Source: ck2net/gen/abi.csv");
        lines.Add($"//   sha256 {manifest.Digest}; one assignment per table word to the image host's <Name>Entry handler.");
        lines.Add("//   Every word is set before Bind checks that none is zero and throws otherwise.");
        lines.Add("");
        lines.Add("using Ck2Net.Api;");
        lines.Add("");
        lines.Add("namespace Ck2Net.Surface;");
        lines.Add("");
        lines.Add("internal sealed unsafe partial class ImageHost");
        lines.Add("{");
        lines.Add("    private static void FillGeneratedTable(ref Ck2NetRuntime.Table table)");
        lines.Add("    {");
        lines.Add("        table.Version = Ck2NetRuntime.Version;");
        foreach (ManifestRow row in manifest.Rows)
        {
            if (row.Name == "Version")
            {
                continue;
            }

            lines.Add($"        table.{row.Name} = &{row.Name}Entry;");
        }

        lines.Add("    }");
        lines.Add("}");
        return string.Join("\n", lines) + "\n";
    }

    private static string BuildTestHostInc(Manifest manifest)
    {
        var lines = new List<string>();
        lines.Add(GeneratedHead);
        lines.Add("//");
        lines.Add("// Source: ck2net/gen/abi.csv");
        lines.Add($"//   sha256 {manifest.Digest}; every function word points at its Stub<Name> stand-in.");
        lines.Add("");
        foreach (ManifestRow row in manifest.Rows)
        {
            if (row.Name == "Version")
            {
                continue;
            }

            lines.Add($"        table->{row.Name} = &Stub{row.Name};");
        }

        return string.Join("\n", lines) + "\n";
    }

    private static (string Returns, string Params) SignatureOf(string native)
    {
        Match match = Regex.Match(native, "^(.*?)\\(__cdecl\\*\\)\\((.*)\\)$");
        if (!match.Success)
        {
            return (native, "");
        }

        return (Regex.Replace(match.Groups[1].Value, "\\s+", ""), match.Groups[2].Value.Trim());
    }

    private static string BuildDocBody(Manifest manifest)
    {
        var groups = new List<KeyValuePair<long, List<ManifestRow>>>();
        var groupIndex = new Dictionary<long, int>();
        foreach (ManifestRow row in manifest.Rows)
        {
            if (!groupIndex.TryGetValue(row.Index, out int index))
            {
                index = groups.Count;
                groupIndex[row.Index] = index;
                groups.Add(new KeyValuePair<long, List<ManifestRow>>(row.Index, new List<ManifestRow>()));
            }

            groups[index].Value.Add(row);
        }

        var lines = new List<string>();
        foreach (KeyValuePair<long, List<ManifestRow>> group in groups)
        {
            var parts = new List<string>();
            foreach (ManifestRow row in group.Value)
            {
                string docs = row.Docs != "" ? $" See {DocsFileFor(row.Docs)} \"{row.Docs}\"." : "";
                if (row.Name == "Version")
                {
                    parts.Add($"`Version` - {row.Returns}; {row.Contract}{docs} (word {row.Word}, v{row.Version})");
                }
                else
                {
                    (string returns, string parameters) = SignatureOf(row.NativeSignature);
                    string paramText = parameters != "" ? $"({parameters})" : "()";
                    parts.Add($"`{row.Name}`{paramText} -> {row.Returns}. {row.Contract}{docs} (word {row.Word}, v{row.Version})");
                }
            }

            lines.Add($"{group.Key}. {string.Join(" ", parts)}");
        }

        return string.Join("\n", lines);
    }

    private static string DocsFileFor(string key)
    {
        return RouteDocs.IsMatch(key) ? HttpDocs : PipelineDocs;
    }

    private static HashSet<string> HeadingTexts(string text)
    {
        var headings = new HashSet<string>(StringComparer.Ordinal);
        foreach (string line in Regex.Split(text, "\\r?\\n"))
        {
            Match match = Regex.Match(line, "^#{1,6}\\s+(.*?)\\s*#*\\s*$");
            if (match.Success)
            {
                headings.Add(match.Groups[1].Value.Trim());
            }
        }

        return headings;
    }

    private static void ValidateDocs(Manifest manifest, string root)
    {
        var headings = new Dictionary<string, HashSet<string>>(StringComparer.Ordinal);
        foreach (ManifestRow row in manifest.Rows)
        {
            if (row.Docs == "")
            {
                continue;
            }

            string relative = DocsFileFor(row.Docs);
            if (!headings.TryGetValue(relative, out HashSet<string>? keys))
            {
                string path = Path.Combine(root, relative.Replace('/', Path.DirectorySeparatorChar));
                if (!File.Exists(path))
                {
                    Fail($"missing {relative}, cited by ck2net/gen/abi.csv line {row.Line} ({row.Name})");
                }

                keys = HeadingTexts(ToolCommon.ReadText(path));
                headings[relative] = keys;
            }

            if (!keys.Contains(row.Docs))
            {
                Fail($"ck2net/gen/abi.csv line {row.Line} ({row.Name}): docs key \"{row.Docs}\" has no heading in {relative}");
            }
        }
    }

    private static string ApplyDoc(string committed, string body, string root)
    {
        int start = committed.IndexOf(MarkStart, StringComparison.Ordinal);
        int end = committed.IndexOf(MarkEnd, StringComparison.Ordinal);
        if (start < 0 || end < 0 || end < start)
        {
            Fail($"docs/ABI.md is missing the {MarkStart} / {MarkEnd} markers");
        }

        _ = root;
        return committed.Substring(0, start + MarkStart.Length) + "\n" + body + "\n" + committed.Substring(end);
    }

    private static string? RowForLine(List<ManifestRow> rows, string line)
    {
        foreach (ManifestRow row in rows.OrderByDescending(row => row.Name.Length))
        {
            if (Regex.IsMatch(line, $"\\b{row.Name}\\b"))
            {
                return row.Name;
            }
        }

        return null;
    }

    private static Mismatch DescribeMismatch(List<ManifestRow> rows, string root, string path, string committed, string generated)
    {
        string[] actual = Regex.Split(committed, "\\r?\\n");
        string[] expected = Regex.Split(generated, "\\r?\\n");
        int length = Math.Max(actual.Length, expected.Length);
        Mismatch? fallback = null;
        for (int index = 0; index < length; index += 1)
        {
            string have = index < actual.Length ? actual[index] : "";
            string want = index < expected.Length ? expected[index] : "";
            if (have == want)
            {
                continue;
            }

            string? row = RowForLine(rows, want) ?? RowForLine(rows, have);
            string relativePath = ToolCommon.RelativeSlash(root, path);
            string text =
                $"{relativePath} disagrees with ck2net/gen/abi.csv at line {index + 1} " +
                $"(row {row ?? "non-row text"}):\n  expected: {want}\n  committed: {have}";
            if (row != null)
            {
                return new Mismatch { Text = text, Named = true };
            }

            fallback ??= new Mismatch { Text = text, Named = false };
        }

        return fallback ?? new Mismatch
        {
            Text = $"{ToolCommon.RelativeSlash(root, path)} disagrees with ck2net/gen/abi.csv",
            Named = false,
        };
    }

    public static int Run(string root, string[] flags)
    {
        string csvPath = Path.Combine(root, "ck2net", "gen", "abi.csv");
        string outCHeader = Path.Combine(root, "ck2net", "Host", "native", "gen", "ck2net_abi_table.g.h");
        string outCsTable = Path.Combine(root, "ck2net", "Api", "Ck2NetRuntime.Table.g.cs");
        string outCsImageHost = Path.Combine(root, "ck2net", "Surface", "Image", "ImageHost.Table.g.cs");
        string outTestHostInc = Path.Combine(root, "ck2net", "Host", "test-host", "ck2net_test_host_table.g.inc");
        string outDoc = Path.Combine(root, "docs", "ABI.md");

        Manifest manifest = LoadRows(root, csvPath);
        ValidateDocs(manifest, root);
        string committedDoc = File.Exists(outDoc) ? ToolCommon.ReadText(outDoc) : "";
        if (committedDoc == "")
        {
            Fail("missing docs/ABI.md");
        }

        var outputs = new List<Output>
        {
            new() { Path = outCHeader, Content = BuildCHeader(manifest) },
            new() { Path = outCsTable, Content = BuildCsTable(manifest) },
            new() { Path = outCsImageHost, Content = BuildImageHost(manifest) },
            new() { Path = outTestHostInc, Content = BuildTestHostInc(manifest) },
            new() { Path = outDoc, Content = ApplyDoc(committedDoc, BuildDocBody(manifest), root) },
        };

        if (flags.Contains("--check"))
        {
            var mismatches = new List<Mismatch>();
            foreach (Output output in outputs)
            {
                if (!File.Exists(output.Path))
                {
                    Fail($"missing {ToolCommon.RelativeSlash(root, output.Path)}; run: {ToolCommon.CommandLine("gen-abi")}");
                }

                string committed = ToolCommon.ReadText(output.Path);
                if (committed == output.Content)
                {
                    continue;
                }

                mismatches.Add(DescribeMismatch(manifest.Rows, root, output.Path, committed, output.Content));
            }

            if (mismatches.Count > 0)
            {
                Mismatch chosen = mismatches.FirstOrDefault(mismatch => mismatch.Named) ?? mismatches[0];
                Fail(chosen.Text);
            }

            string fillPath = Path.Combine(root, "ck2net", "Plugin", "ck2net.cpp");
            if (!File.Exists(fillPath))
            {
                Fail("missing ck2net/Plugin/ck2net.cpp");
            }

            string fillText = ToolCommon.ReadText(fillPath);
            foreach (ManifestRow row in manifest.Rows)
            {
                if (row.Name == "Version")
                {
                    continue;
                }

                if (Regex.IsMatch(fillText, $"table->{row.Name}\\s*="))
                {
                    continue;
                }

                Fail($"ck2net/Plugin/ck2net.cpp FillTable does not assign row {row.Name}; " +
                     "add the ABI entry's value there");
            }

            Console.WriteLine(
                $"gen-abi: ok - {manifest.Rows.Count} table words, ABI version {manifest.Version}, " +
                $"{manifest.Rows.Count * 8} bytes, {manifest.Rows.Count(row => row.Docs != "")} docs keys resolve; " +
                "every mirror matches ck2net/gen/abi.csv");
            return 0;
        }

        foreach (Output output in outputs)
        {
            ToolCommon.WriteText(output.Path, output.Content);
            Console.WriteLine("wrote " + ToolCommon.RelativeSlash(root, output.Path));
        }

        return 0;
    }
}
