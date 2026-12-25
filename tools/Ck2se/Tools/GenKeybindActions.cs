using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public enum KeybindActionKind
{
    Gui = 0,
    EngineHold = 1,
    EngineTap = 2,
}

public sealed class KeybindActionDeclaration
{
    public string Source = "";
    public string File = "";
    public string Window = "";
    public string WindowPath = "";
    public string Container = "";
    public string Element = "";
    public string ElementType = "";
    public string Property = "";
    public string Key = "";
    public string Chord = "";
    public bool Bound;
    public int Line;

    public string DisplayPath => WindowPath != "" ? WindowPath : Container;
}

public sealed class KeybindAction
{
    public string Id = "";
    public string Group = "";
    public List<string> Groups = new();
    public string Label = "";
    public string DefaultChord = "";
    public string Property = "";
    public string Source = "";
    public KeybindActionKind Kind;
    public bool Divergent;
    public List<KeybindActionDeclaration> Declarations = new();
}

public sealed class KeybindActionTable
{
    public List<KeybindAction> Actions = new();
    public int GuiActionCount;
    public int EngineActionCount;
    public int DeclarationCount;
    public int DivergentActionCount;
    public int UnboundDeclarationCount;
    public int GroupPathCount;
    public string BindingsDigest = "";
    public string EngineDigest = "";
}

public static class GenKeybindActions
{
    private const string BindingsRelative = "ck2keybind/gen/bindings.csv";
    private const string EngineRelative = "ck2keybind/gen/engine-actions.csv";
    private const string OutputRelative = "ck2keybind/src/ck2keybind_action_table.h";

    private static readonly string[] BindingsColumns =
    {
        "source", "file", "window", "window_path", "container", "element", "element_type", "property", "key",
        "bound", "line",
    };

    private static readonly string[] EngineColumns = { "id", "label", "kind", "default_chord" };

    private static readonly Dictionary<string, string> NamedKeys = new(StringComparer.Ordinal)
    {
        ["ESCAPE"] = "ESCAPE",
        ["ENTER"] = "ENTER",
        ["SPACE"] = "SPACE",
        ["TAB"] = "TAB",
        ["BACKSPACE"] = "BACKSPACE",
        ["DEL"] = "DEL",
        ["INSERT"] = "INSERT",
        ["HOME"] = "HOME",
        ["END"] = "END",
        ["PAGE_UP"] = "PAGE_UP",
        ["PAGEUP"] = "PAGE_UP",
        ["PAGE_DOWN"] = "PAGE_DOWN",
        ["PAGEDOWN"] = "PAGE_DOWN",
        ["LEFT"] = "LEFT",
        ["RIGHT"] = "RIGHT",
        ["UP"] = "UP",
        ["DOWN"] = "DOWN",
        ["KP_ENTER"] = "KP_ENTER",
        ["F1"] = "F1", ["F2"] = "F2", ["F3"] = "F3", ["F4"] = "F4", ["F5"] = "F5", ["F6"] = "F6",
        ["F7"] = "F7", ["F8"] = "F8", ["F9"] = "F9", ["F10"] = "F10", ["F11"] = "F11", ["F12"] = "F12",
    };

    private static readonly Dictionary<char, string> PunctuationKeys = new()
    {
        [','] = "COMMA",
        ['.'] = "PERIOD",
        ['-'] = "MINUS",
        ['?'] = "SHIFT+SLASH",
        ['/'] = "SLASH",
        [';'] = "SEMICOLON",
        ['\''] = "APOSTROPHE",
        ['`'] = "GRAVE",
        ['['] = "LEFT_BRACKET",
        [']'] = "RIGHT_BRACKET",
        ['\\'] = "BACKSLASH",
        ['='] = "EQUALS",
    };

    private static readonly HashSet<string> CanonicalKeyNames = new(StringComparer.Ordinal)
    {
        "MINUS", "EQUALS", "LEFT_BRACKET", "RIGHT_BRACKET", "BACKSLASH", "SEMICOLON", "APOSTROPHE", "GRAVE",
        "COMMA", "PERIOD", "SLASH", "ESCAPE", "ENTER", "SPACE", "TAB", "BACKSPACE", "DEL", "INSERT", "HOME",
        "END", "PAGE_UP", "PAGE_DOWN", "LEFT", "RIGHT", "UP", "DOWN", "KP_ENTER",
        "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
    };

    private static readonly Regex ActionIdPattern = new(@"^[A-Za-z0-9_.]+$", RegexOptions.CultureInvariant);

    public static string CanonicalChord(string censusKey)
    {
        if (censusKey == "") return "";
        if (NamedKeys.TryGetValue(censusKey, out string? named)) return named;
        if (censusKey.Length == 1)
        {
            char c = censusKey[0];
            if (c >= 'a' && c <= 'z') return char.ToUpperInvariant(c).ToString();
            if (c >= 'A' && c <= 'Z') return "SHIFT+" + c;
            if (c >= '0' && c <= '9') return c.ToString();
            if (PunctuationKeys.TryGetValue(c, out string? punctuation)) return punctuation;
        }

        throw new ToolException($"census key '{censusKey}' is not a named key or a supported single character");
    }

    public static string LabelFor(string element, string property)
    {
        var builder = new StringBuilder();
        for (int index = 0; index < element.Length; index += 1)
        {
            char c = element[index];
            if (c == '_')
            {
                if (builder.Length > 0 && builder[^1] != ' ') builder.Append(' ');
                continue;
            }

            if (index > 0 && char.IsUpper(c) &&
                (char.IsLower(element[index - 1]) || char.IsDigit(element[index - 1])))
            {
                builder.Append(' ');
            }

            builder.Append(c);
        }

        string text = Regex.Replace(builder.ToString().Trim(), " +", " ");
        if (text.Length > 0)
        {
            text = char.ToUpperInvariant(text[0]) + text.Substring(1);
        }

        if (property == "priority_shortcut")
        {
            text += " (priority)";
        }

        return text;
    }

    private static List<List<string>> ParseCsvRecords(string text)
    {
        if (text.Length > 0 && text[0] == '\uFEFF')
        {
            text = text.Substring(1);
        }

        var records = new List<List<string>>();
        var fields = new List<string>();
        var field = new StringBuilder();
        bool quoted = false;
        int index = 0;
        while (index < text.Length)
        {
            char c = text[index];
            if (quoted)
            {
                if (c == '"')
                {
                    if (index + 1 < text.Length && text[index + 1] == '"')
                    {
                        field.Append('"');
                        index += 2;
                        continue;
                    }

                    quoted = false;
                    index += 1;
                    continue;
                }

                field.Append(c);
                index += 1;
                continue;
            }

            if (c == '"')
            {
                quoted = true;
                index += 1;
                continue;
            }

            if (c == ',')
            {
                fields.Add(field.ToString());
                field.Clear();
                index += 1;
                continue;
            }

            if (c == '\r' || c == '\n')
            {
                fields.Add(field.ToString());
                field.Clear();
                if (fields.Count > 1 || fields[0] != "")
                {
                    records.Add(fields);
                }

                fields = new List<string>();
                if (c == '\r' && index + 1 < text.Length && text[index + 1] == '\n')
                {
                    index += 2;
                }
                else
                {
                    index += 1;
                }

                continue;
            }

            field.Append(c);
            index += 1;
        }

        if (quoted)
        {
            throw new ToolException("CSV has an unterminated quoted field");
        }

        if (field.Length > 0 || fields.Count > 0)
        {
            fields.Add(field.ToString());
            if (fields.Count > 1 || fields[0] != "")
            {
                records.Add(fields);
            }
        }

        return records;
    }

    private static Dictionary<string, string> MakeRow(string[] header, List<string> fields, string file, int record)
    {
        if (fields.Count != header.Length)
        {
            throw new ToolException($"{file} record {record}: expected {header.Length} columns, found {fields.Count}");
        }

        var row = new Dictionary<string, string>(StringComparer.Ordinal);
        for (int index = 0; index < header.Length; index += 1)
        {
            row[header[index]] = fields[index];
        }

        return row;
    }

    private static void RequireHeader(List<List<string>> records, string[] expected, string file)
    {
        if (records.Count == 0)
        {
            throw new ToolException($"{file} is empty");
        }

        if (records[0].Count != expected.Length)
        {
            throw new ToolException($"{file}: expected header '{string.Join(",", expected)}'");
        }

        for (int index = 0; index < expected.Length; index += 1)
        {
            if (records[0][index] != expected[index])
            {
                throw new ToolException($"{file}: expected header '{string.Join(",", expected)}'");
            }
        }
    }

    private static List<KeybindActionDeclaration> ParseBindings(string text)
    {
        List<List<string>> records = ParseCsvRecords(text);
        RequireHeader(records, BindingsColumns, "bindings.csv");
        var declarations = new List<KeybindActionDeclaration>();
        for (int index = 1; index < records.Count; index += 1)
        {
            Dictionary<string, string> row = MakeRow(BindingsColumns, records[index], "bindings.csv", index + 1);
            string source = row["source"];
            string file = row["file"];
            string element = row["element"];
            string elementType = row["element_type"];
            string property = row["property"];
            string key = row["key"];
            string boundText = row["bound"];
            string lineText = row["line"];
            if (source == "") throw new ToolException($"bindings.csv record {index + 1}: empty source");
            if (file == "") throw new ToolException($"bindings.csv record {index + 1}: empty file");
            if (element == "") throw new ToolException($"bindings.csv record {index + 1}: empty element");
            if (elementType == "") throw new ToolException($"bindings.csv record {index + 1}: empty element_type");
            if (property != "shortcut" && property != "priority_shortcut")
            {
                throw new ToolException($"bindings.csv record {index + 1}: unknown property '{property}'");
            }

            if (boundText != "yes" && boundText != "no")
            {
                throw new ToolException($"bindings.csv record {index + 1}: bound must be yes or no");
            }

            bool bound = boundText == "yes";
            if (bound != (key != ""))
            {
                throw new ToolException($"bindings.csv record {index + 1}: bound '{boundText}' does not match key '{key}'");
            }

            if (!int.TryParse(lineText, NumberStyles.None, CultureInfo.InvariantCulture, out int line) || line <= 0)
            {
                throw new ToolException($"bindings.csv record {index + 1}: invalid line '{lineText}'");
            }

            declarations.Add(new KeybindActionDeclaration
            {
                Source = source,
                File = file,
                Window = row["window"],
                WindowPath = row["window_path"],
                Container = row["container"],
                Element = element,
                ElementType = elementType,
                Property = property,
                Key = key,
                Chord = CanonicalChord(key),
                Bound = bound,
                Line = line,
            });
        }

        if (declarations.Count == 0)
        {
            throw new ToolException("bindings.csv has no declaration rows");
        }

        return declarations;
    }

    private static bool IsCanonicalKeyName(string name)
    {
        if (CanonicalKeyNames.Contains(name)) return true;
        if (name.Length == 1)
        {
            char c = name[0];
            return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        }

        return false;
    }

    private static void ValidateCanonicalChord(string chord)
    {
        if (chord == "") return;
        string[] parts = chord.Split('+');
        string key = parts[^1];
        if (!IsCanonicalKeyName(key))
        {
            throw new ToolException($"default chord '{chord}' has an unknown key '{key}'");
        }

        var expected = new[] { "CTRL", "ALT", "SHIFT" };
        int next = 0;
        for (int index = 0; index < parts.Length - 1; index += 1)
        {
            while (next < expected.Length && expected[next] != parts[index]) next += 1;
            if (next >= expected.Length)
            {
                throw new ToolException($"default chord '{chord}' has an invalid modality order");
            }

            next += 1;
        }
    }

    private static KeybindAction BuildGuiAction(
        string element,
        string property,
        List<KeybindActionDeclaration> declarations)
    {
        string id = element + "." + property;
        if (!ActionIdPattern.IsMatch(id))
        {
            throw new ToolException($"action id '{id}' contains characters outside [A-Za-z0-9_.]");
        }

        var chords = new HashSet<string>(StringComparer.Ordinal);
        var chordCounts = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (KeybindActionDeclaration declaration in declarations)
        {
            chords.Add(declaration.Chord);
            if (!declaration.Bound) continue;
            chordCounts.TryGetValue(declaration.Chord, out int count);
            chordCounts[declaration.Chord] = count + 1;
        }

        string defaultChord = "";
        if (chordCounts.Count > 0)
        {
            int max = chordCounts.Values.Max();
            foreach (KeybindActionDeclaration declaration in declarations)
            {
                if (!declaration.Bound) continue;
                if (chordCounts[declaration.Chord] == max)
                {
                    defaultChord = declaration.Chord;
                    break;
                }
            }
        }

        var groups = new List<string>();
        foreach (KeybindActionDeclaration declaration in declarations)
        {
            string path = declaration.DisplayPath;
            if (!groups.Contains(path, StringComparer.Ordinal)) groups.Add(path);
        }

        return new KeybindAction
        {
            Id = id,
            Group = groups.Count == 1 ? groups[0] : "multiple",
            Groups = groups,
            Label = LabelFor(element, property),
            DefaultChord = defaultChord,
            Property = property,
            Source = declarations[0].Source,
            Kind = KeybindActionKind.Gui,
            Divergent = chords.Count > 1,
            Declarations = declarations,
        };
    }

    private static List<KeybindAction> ParseEngineActions(string text)
    {
        List<List<string>> records = ParseCsvRecords(text);
        RequireHeader(records, EngineColumns, "engine-actions.csv");
        var actions = new List<KeybindAction>();
        for (int index = 1; index < records.Count; index += 1)
        {
            Dictionary<string, string> row = MakeRow(EngineColumns, records[index], "engine-actions.csv", index + 1);
            string id = row["id"];
            string label = row["label"];
            string kindText = row["kind"];
            string defaultChord = row["default_chord"];
            if (!ActionIdPattern.IsMatch(id) || !id.StartsWith("engine.", StringComparison.Ordinal))
            {
                throw new ToolException($"engine-actions.csv record {index + 1}: invalid id '{id}'");
            }

            if (label == "")
            {
                throw new ToolException($"engine-actions.csv record {index + 1}: empty label");
            }

            KeybindActionKind kind = kindText switch
            {
                "engine_hold" => KeybindActionKind.EngineHold,
                "engine_tap" => KeybindActionKind.EngineTap,
                _ => throw new ToolException($"engine-actions.csv record {index + 1}: unknown kind '{kindText}'"),
            };
            ValidateCanonicalChord(defaultChord);
            actions.Add(new KeybindAction
            {
                Id = id,
                Group = "Engine",
                Groups = new List<string> { "Engine" },
                Label = label,
                DefaultChord = defaultChord,
                Property = "",
                Source = "ck2keybind",
                Kind = kind,
                Divergent = false,
                Declarations = new List<KeybindActionDeclaration>(),
            });
        }

        return actions;
    }

    public static KeybindActionTable BuildTable(string bindingsCsvText, string engineCsvText)
    {
        List<KeybindActionDeclaration> declarations = ParseBindings(bindingsCsvText);

        var orderedKeys = new List<(string Element, string Property)>();
        var groups = new Dictionary<(string Element, string Property), List<KeybindActionDeclaration>>();
        foreach (KeybindActionDeclaration declaration in declarations)
        {
            (string, string) groupKey = (declaration.Element, declaration.Property);
            if (!groups.TryGetValue(groupKey, out List<KeybindActionDeclaration>? list))
            {
                list = new List<KeybindActionDeclaration>();
                groups[groupKey] = list;
                orderedKeys.Add(groupKey);
            }

            list.Add(declaration);
        }

        var guiActions = orderedKeys
            .Select(key => BuildGuiAction(key.Element, key.Property, groups[key]))
            .OrderBy(action => action.Id, StringComparer.Ordinal)
            .ToList();
        List<KeybindAction> engineActions = ParseEngineActions(engineCsvText);
        var all = new List<KeybindAction>(guiActions.Count + engineActions.Count);
        all.AddRange(guiActions);
        all.AddRange(engineActions);

        var seen = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (KeybindAction action in all)
        {
            if (seen.TryGetValue(action.Id, out string? previous))
            {
                throw new ToolException($"action id '{action.Id}' collides case-insensitively with '{previous}'");
            }

            seen[action.Id] = action.Id;
        }

        var table = new KeybindActionTable
        {
            Actions = all,
            GuiActionCount = guiActions.Count,
            EngineActionCount = engineActions.Count,
            BindingsDigest = ToolCommon.Sha256Hex(bindingsCsvText),
            EngineDigest = ToolCommon.Sha256Hex(engineCsvText),
        };
        foreach (KeybindAction action in all)
        {
            table.DeclarationCount += action.Declarations.Count;
            table.GroupPathCount += action.Groups.Count;
            if (action.Divergent) table.DivergentActionCount += 1;
            table.UnboundDeclarationCount += action.Declarations.Count(declaration => !declaration.Bound);
        }

        return table;
    }

    private static string KindName(KeybindActionKind kind)
    {
        return kind switch
        {
            KeybindActionKind.Gui => "ActionKind::kGui",
            KeybindActionKind.EngineHold => "ActionKind::kEngineHold",
            KeybindActionKind.EngineTap => "ActionKind::kEngineTap",
            _ => throw new ToolException($"unknown action kind {(int)kind}"),
        };
    }

    public static string RenderHeader(KeybindActionTable table)
    {
        var lines = new List<string>
        {
            "// GENERATED FILE - do not edit. Regenerate with: " + ToolCommon.CommandLine("gen-keybind-actions"),
            "//",
            $"// Source: {BindingsRelative} (sha256 {table.BindingsDigest})",
            $"//   {table.DeclarationCount} declarations, {table.GuiActionCount} GUI element+property actions,",
            $"//   {table.UnboundDeclarationCount} unbound declarations, {table.DivergentActionCount} divergent groups.",
            $"// Source: {EngineRelative} (sha256 {table.EngineDigest})",
            $"//   {table.EngineActionCount} fixed engine actions; {table.Actions.Count} actions total.",
            "//",
            "// GUI action id is the exact <element>.<property> group; the group field is the shared",
            "// declaration window path (window_path, else container for eu3dialogtype rows), or",
            "// \"multiple\". defaultChord is the most frequent bound chord; ties follow census order.",
            "// A divergent action keeps the per-declaration vanilla chord in each declaration row.",
            "// Action ids are ASCII and unique case-insensitively; live element-name lookup is",
            "// case-insensitive, so match ids with an ordinal-ignore-case comparison.",
            "",
            "#ifndef CK2KEYBIND_ACTION_TABLE_H",
            "#define CK2KEYBIND_ACTION_TABLE_H",
            "",
            "#include <cstdint>",
            "",
            "namespace ck2keybind",
            "{",
            "namespace action_table",
            "{",
            "    enum class ActionKind : std::uint8_t",
            "    {",
            "        kGui = 0,",
            "        kEngineHold = 1,",
            "        kEngineTap = 2,",
            "    };",
            "",
            "    struct Declaration",
            "    {",
            "        const char* file;",
            "        const char* window;",
            "        const char* windowPath;   // census window_path, else the container (eu3dialogtype)",
            "        const char* container;",
            "        const char* element;",
            "        const char* property;",
            "        const char* key;          // raw census key text; \"\" when unbound",
            "        const char* chord;        // canonical chord; \"\" when unbound",
            "        std::int32_t line;",
            "        bool bound;",
            "    };",
            "",
            "    struct GroupPath",
            "    {",
            "        const char* actionId;",
            "        const char* path;",
            "    };",
            "",
            "    struct Action",
            "    {",
            "        const char* id;",
            "        const char* group;",
            "        const char* label;",
            "        const char* defaultChord;",
            "        const char* property;",
            "        const char* source;",
            "        ActionKind kind;",
            "        bool divergent;",
            "        std::uint16_t declarationCount;",
            "        std::uint16_t firstDeclaration;",
            "        std::uint16_t groupPathCount;",
            "        std::uint16_t firstGroupPath;",
            "    };",
            "",
            $"    inline constexpr int kActionCount = {table.Actions.Count};",
            $"    inline constexpr int kGuiActionCount = {table.GuiActionCount};",
            $"    inline constexpr int kEngineActionCount = {table.EngineActionCount};",
            $"    inline constexpr int kDeclarationCount = {table.DeclarationCount};",
            $"    inline constexpr int kGroupPathCount = {table.GroupPathCount};",
            $"    inline constexpr int kDivergentActionCount = {table.DivergentActionCount};",
            "",
            "    inline constexpr Declaration kDeclarations[kDeclarationCount] = {",
        };

        var declarationRows = new List<string>();
        foreach (KeybindAction action in table.Actions)
        {
            foreach (KeybindActionDeclaration declaration in action.Declarations)
            {
                declarationRows.Add(
                    "        {" + ToolCommon.QuoteC(declaration.File) + ", " +
                    ToolCommon.QuoteC(declaration.Window) + ", " +
                    ToolCommon.QuoteC(declaration.DisplayPath) + ", " +
                    ToolCommon.QuoteC(declaration.Container) + ", " +
                    ToolCommon.QuoteC(declaration.Element) + ", " +
                    ToolCommon.QuoteC(declaration.Property) + ", " +
                    ToolCommon.QuoteC(declaration.Key) + ", " +
                    ToolCommon.QuoteC(declaration.Chord) + ", " +
                    declaration.Line.ToString(CultureInfo.InvariantCulture) + ", " +
                    (declaration.Bound ? "true" : "false") + "},");
            }
        }

        lines.AddRange(declarationRows);
        lines.Add("    };");
        lines.Add("");
        lines.Add("    inline constexpr GroupPath kGroupPaths[kGroupPathCount] = {");
        foreach (KeybindAction action in table.Actions)
        {
            foreach (string path in action.Groups)
            {
                lines.Add("        {" + ToolCommon.QuoteC(action.Id) + ", " + ToolCommon.QuoteC(path) + "},");
            }
        }

        lines.Add("    };");
        lines.Add("");
        lines.Add("    inline constexpr Action kActions[kActionCount] = {");
        int firstDeclaration = 0;
        int firstGroupPath = 0;
        foreach (KeybindAction action in table.Actions)
        {
            lines.Add(
                "        {" + ToolCommon.QuoteC(action.Id) + ", " +
                ToolCommon.QuoteC(action.Group) + ", " +
                ToolCommon.QuoteC(action.Label) + ", " +
                ToolCommon.QuoteC(action.DefaultChord) + ", " +
                ToolCommon.QuoteC(action.Property) + ", " +
                ToolCommon.QuoteC(action.Source) + ", " +
                KindName(action.Kind) + ", " +
                (action.Divergent ? "true" : "false") + ", " +
                action.Declarations.Count.ToString(CultureInfo.InvariantCulture) + ", " +
                firstDeclaration.ToString(CultureInfo.InvariantCulture) + ", " +
                action.Groups.Count.ToString(CultureInfo.InvariantCulture) + ", " +
                firstGroupPath.ToString(CultureInfo.InvariantCulture) + "},");
            firstDeclaration += action.Declarations.Count;
            firstGroupPath += action.Groups.Count;
        }

        lines.Add("    };");
        lines.Add("");
        lines.Add("} // namespace action_table");
        lines.Add("} // namespace ck2keybind");
        lines.Add("");
        lines.Add("#endif // CK2KEYBIND_ACTION_TABLE_H");
        return string.Join("\n", lines) + "\n";
    }

    private static void PrintCensusSummary(BindingCensus census)
    {
        Console.WriteLine(
            $"census: {census.Files} files, {census.WindowBlocks} windowType blocks, " +
            $"{census.Bindings.Count} declarations ({census.Unbound} unbound), {census.Issues.Count} parse issues");
        foreach (CensusParseIssue issue in census.Issues.Take(20))
        {
            Console.WriteLine($"  {issue.File}:{issue.Line}:{issue.Column} {issue.Message}");
        }

        if (census.Issues.Count > 20)
        {
            Console.WriteLine($"  ... {census.Issues.Count - 20} more parse issues");
        }
    }

    private static string? GetOption(string[] flags, string name)
    {
        for (int index = 0; index < flags.Length; index += 1)
        {
            if (flags[index] == name)
            {
                if (index + 1 >= flags.Length) throw new ToolException($"{name} needs a value");
                return flags[index + 1];
            }
        }

        return null;
    }

    private static int RunRefresh(string root, string[] flags)
    {
        bool check = flags.Contains("--check");
        string? game = GetOption(flags, "--game");
        string? outOption = GetOption(flags, "--out");
        for (int index = 0; index < flags.Length; index += 1)
        {
            string flag = flags[index];
            if (flag == "--refresh" || flag == "--check") continue;
            if (flag == "--game" || flag == "--out")
            {
                index += 1;
                if (index >= flags.Length) throw new ToolException($"{flag} needs a value");
                continue;
            }

            if (!flag.StartsWith("--", StringComparison.Ordinal) && game == null)
            {
                game = flag;
                continue;
            }

            throw new ToolException($"unknown option '{flag}'");
        }

        if (game == null)
        {
            throw new ToolException("--refresh requires --game <CK2 install folder>");
        }

        string gameDir = Path.GetFullPath(game);
        if (!Directory.Exists(gameDir))
        {
            throw new ToolException($"game folder '{game}' does not exist");
        }

        string outPath = outOption != null
            ? Path.GetFullPath(outOption)
            : Path.Combine(root, "ck2keybind", "gen", "bindings.csv");
        string prefix = gameDir.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar) +
                        Path.DirectorySeparatorChar;
        if (outPath.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
        {
            throw new ToolException($"refusing to write '{outPath}' inside the game folder");
        }

        BindingCensus census = GuiBindingsCensus.BuildCensusFromGame(gameDir);
        string csv = GuiBindingsCensus.BindingsToCsv(census.Bindings);
        PrintCensusSummary(census);
        if (check)
        {
            if (!File.Exists(outPath))
            {
                Console.Error.WriteLine($"missing {outPath}; run: {ToolCommon.CommandLine("gen-keybind-actions")} --refresh --game <CK2 install folder>");
                return 1;
            }

            string committed = ToolCommon.ReadText(outPath);
            if (committed != csv)
            {
                Console.Error.WriteLine($"{Path.GetFileName(outPath)} does not match the game interface census; run: {ToolCommon.CommandLine("gen-keybind-actions")} --refresh --game <CK2 install folder>");
                return 1;
            }

            Console.WriteLine($"{Path.GetFileName(outPath)} matches the game interface census");
            return 0;
        }

        ToolCommon.WriteText(outPath, csv);
        Console.WriteLine($"wrote {outPath}");
        return 0;
    }

    public static int Run(string root, string[] flags)
    {
        if (flags.Contains("--refresh"))
        {
            return RunRefresh(root, flags);
        }

        foreach (string flag in flags)
        {
            if (flag != "--check")
            {
                throw new ToolException($"unknown option '{flag}'");
            }
        }

        bool check = flags.Contains("--check");
        string bindingsPath = Path.Combine(root, "ck2keybind", "gen", "bindings.csv");
        string enginePath = Path.Combine(root, "ck2keybind", "gen", "engine-actions.csv");
        string outPath = Path.Combine(root, "ck2keybind", "src", "ck2keybind_action_table.h");
        if (!File.Exists(bindingsPath))
        {
            throw new ToolException($"missing {bindingsPath}");
        }

        if (!File.Exists(enginePath))
        {
            throw new ToolException($"missing {enginePath}");
        }

        string bindingsCsv = ToolCommon.ReadText(bindingsPath);
        string engineCsv = ToolCommon.ReadText(enginePath);
        KeybindActionTable table = BuildTable(bindingsCsv, engineCsv);
        string generated = RenderHeader(table);

        if (check)
        {
            if (!File.Exists(outPath))
            {
                Console.Error.WriteLine($"missing {outPath}; run: {ToolCommon.CommandLine("gen-keybind-actions")}");
                return 1;
            }

            string committed = ToolCommon.ReadText(outPath);
            if (committed != generated)
            {
                Console.Error.WriteLine(
                    "ck2keybind_action_table.h does not match the census; run: " +
                    ToolCommon.CommandLine("gen-keybind-actions"));
                return 1;
            }

            Console.WriteLine("ck2keybind_action_table.h matches the census");
            return 0;
        }

        ToolCommon.WriteText(outPath, generated);
        Console.WriteLine(
            $"wrote {outPath}: {table.Actions.Count} actions ({table.GuiActionCount} GUI, " +
            $"{table.EngineActionCount} engine), {table.DeclarationCount} declarations");
        return 0;
    }
}
