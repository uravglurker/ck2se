using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public sealed class CensusBinding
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
    public bool Bound;
    public int Line;
}

public sealed class CensusParseIssue
{
    public string File = "";
    public int Line;
    public int Column;
    public string Message = "";
    public string? Token;
}

public sealed class BindingCensus
{
    public List<CensusBinding> Bindings = new();
    public List<CensusParseIssue> Issues = new();
    public int Files;
    public int WindowBlocks;
    public int Unbound;
    public int UnnamedBindings;
}

internal enum GuiTokenKind
{
    Word,
    String,
    Operator,
    Open,
    Close,
    Eof,
}

internal readonly record struct GuiSourcePos(int Line, int Column);

internal sealed class GuiToken
{
    public GuiTokenKind Kind;
    public string Text = "";
    public string? Message;
    public GuiSourcePos Pos;
}

internal enum GuiValueKind
{
    Word,
    Number,
    String,
    List,
}

internal sealed class GuiValue
{
    public GuiValueKind Kind;
    public string Text = "";
    public List<GuiValue>? Items;
    public GuiSourcePos Pos;
}

internal sealed class GuiClause
{
    public string Key = "";
    public string? Operator;
    public GuiValue? Value;
    public List<GuiClause> Children = new();
    public List<GuiClause> ElseChain = new();
    public string Composition = "and";
    public GuiSourcePos Pos;
}

internal sealed class GuiParser
{
    private static readonly HashSet<string> Operators = new(StringComparer.Ordinal)
    {
        "=", "==", "!=", "<", "<=", ">", ">=",
    };

    private static readonly HashSet<string> IfKeys = new(StringComparer.Ordinal) { "trigger_if", "if" };
    private static readonly HashSet<string> ElseKeys = new(StringComparer.Ordinal)
    {
        "trigger_else_if", "trigger_else", "else_if", "else",
    };

    private static readonly Regex NumberPattern = new(@"^[+-]?(\d+(\.\d+)*|\.\d+)$", RegexOptions.CultureInvariant);

    private sealed class Cursor
    {
        public List<GuiToken> Tokens = new();
        public int Index;
    }

    private readonly List<GuiClause> _clauses = new();
    private readonly List<GuiToken> _issueTokens = new();
    private readonly Cursor _cursor;

    private GuiParser(List<GuiToken> tokens, List<GuiToken> lexIssues)
    {
        _issueTokens.AddRange(lexIssues);
        _cursor = new Cursor { Tokens = tokens };
    }

    private static bool IsWordStop(char c)
    {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '{' || c == '}' || c == '#' ||
               c == '"' || c == '=' || c == '<' || c == '>' || c == '!';
    }

    private static bool IsWhitespace(char c)
    {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    private static string CompositionFor(string key)
    {
        string upper = key.ToUpperInvariant();
        if (upper == "OR") return "or";
        if (upper == "NOT") return "not";
        if (upper == "NOR") return "nor";
        return "and";
    }

    private static bool IsNumericText(string text)
    {
        return NumberPattern.IsMatch(text);
    }

    private static string JsonText(string text)
    {
        return ToolCommon.JsonQuote(text);
    }

    private static string Describe(GuiToken token)
    {
        switch (token.Kind)
        {
            case GuiTokenKind.Eof:
                return "end of file";
            case GuiTokenKind.Open:
                return "'{'";
            case GuiTokenKind.Close:
                return "'}'";
            case GuiTokenKind.String:
                return "string " + JsonText(token.Text);
            case GuiTokenKind.Operator:
                return "operator " + JsonText(token.Text);
            default:
                return "word " + JsonText(token.Text);
        }
    }

    private static (List<GuiToken> Tokens, List<GuiToken> Issues) Tokenize(string text)
    {
        var tokens = new List<GuiToken>();
        var issues = new List<GuiToken>();
        int index = 0;
        int line = 1;
        int column = 1;

        void Advance(int count)
        {
            for (int i = 0; i < count && index < text.Length; i += 1)
            {
                if (text[index] == '\n')
                {
                    line += 1;
                    column = 1;
                }
                else
                {
                    column += 1;
                }

                index += 1;
            }
        }

        GuiSourcePos Pos()
        {
            return new GuiSourcePos(line, column);
        }

        while (index < text.Length)
        {
            char c = text[index];
            if (IsWhitespace(c))
            {
                Advance(1);
                continue;
            }

            if (c == '#')
            {
                while (index < text.Length && text[index] != '\n') Advance(1);
                continue;
            }

            if (c == '{')
            {
                tokens.Add(new GuiToken { Kind = GuiTokenKind.Open, Text = "{", Pos = Pos() });
                Advance(1);
                continue;
            }

            if (c == '}')
            {
                tokens.Add(new GuiToken { Kind = GuiTokenKind.Close, Text = "}", Pos = Pos() });
                Advance(1);
                continue;
            }

            if (c == '"')
            {
                GuiSourcePos start = Pos();
                Advance(1);
                int startIndex = index;
                bool closed = false;
                while (index < text.Length)
                {
                    if (text[index] == '\\' && index + 1 < text.Length && text[index + 1] == '"')
                    {
                        Advance(2);
                        continue;
                    }

                    if (text[index] == '"')
                    {
                        closed = true;
                        break;
                    }

                    Advance(1);
                }

                string inner = text.Substring(startIndex, index - startIndex);
                if (closed)
                {
                    Advance(1);
                }
                else
                {
                    string shortInner = inner.Length > 40 ? inner.Substring(0, 40) : inner;
                    issues.Add(new GuiToken
                    {
                        Kind = GuiTokenKind.String,
                        Text = shortInner,
                        Message = "unterminated quoted string",
                        Pos = start,
                    });
                }

                tokens.Add(new GuiToken { Kind = GuiTokenKind.String, Text = inner, Pos = start });
                continue;
            }

            if (c == '=')
            {
                GuiSourcePos start = Pos();
                if (index + 1 < text.Length && text[index + 1] == '=')
                {
                    tokens.Add(new GuiToken { Kind = GuiTokenKind.Operator, Text = "==", Pos = start });
                    Advance(2);
                }
                else if (index + 1 < text.Length && text[index + 1] == '?')
                {
                    tokens.Add(new GuiToken { Kind = GuiTokenKind.Operator, Text = "=?", Pos = start });
                    Advance(2);
                }
                else
                {
                    tokens.Add(new GuiToken { Kind = GuiTokenKind.Operator, Text = "=", Pos = start });
                    Advance(1);
                }

                continue;
            }

            if (c == '<' || c == '>')
            {
                GuiSourcePos start = Pos();
                if (index + 1 < text.Length && text[index + 1] == '=')
                {
                    tokens.Add(new GuiToken { Kind = GuiTokenKind.Operator, Text = c + "=", Pos = start });
                    Advance(2);
                }
                else
                {
                    tokens.Add(new GuiToken { Kind = GuiTokenKind.Operator, Text = c.ToString(), Pos = start });
                    Advance(1);
                }

                continue;
            }

            if (c == '!')
            {
                GuiSourcePos start = Pos();
                if (index + 1 < text.Length && text[index + 1] == '=')
                {
                    tokens.Add(new GuiToken { Kind = GuiTokenKind.Operator, Text = "!=", Pos = start });
                    Advance(2);
                }
                else
                {
                    issues.Add(new GuiToken
                    {
                        Kind = GuiTokenKind.Operator,
                        Text = "!",
                        Message = "unexpected '!' (not part of an operator)",
                        Pos = start,
                    });
                    Advance(1);
                }

                continue;
            }

            GuiSourcePos wordStartPos = Pos();
            int wordStart = index;
            while (index < text.Length && !IsWordStop(text[index])) Advance(1);
            if (index == wordStart)
            {
                issues.Add(new GuiToken
                {
                    Kind = GuiTokenKind.Word,
                    Text = c.ToString(),
                    Message = "unexpected character " + JsonText(c.ToString()),
                    Pos = wordStartPos,
                });
                Advance(1);
                continue;
            }

            tokens.Add(new GuiToken
            {
                Kind = GuiTokenKind.Word,
                Text = text.Substring(wordStart, index - wordStart),
                Pos = wordStartPos,
            });
        }

        tokens.Add(new GuiToken { Kind = GuiTokenKind.Eof, Text = "", Pos = Pos() });
        return (tokens, issues);
    }

    private GuiToken Peek(int ahead = 0)
    {
        int at = _cursor.Index + ahead;
        return at < _cursor.Tokens.Count ? _cursor.Tokens[at] : _cursor.Tokens[^1];
    }

    private GuiToken Next()
    {
        GuiToken token = Peek();
        if (token.Kind != GuiTokenKind.Eof) _cursor.Index += 1;
        return token;
    }

    private void AddIssue(GuiToken issue)
    {
        _issueTokens.Add(issue);
    }

    private GuiValue? ValueFromToken()
    {
        GuiToken token = Peek();
        GuiSourcePos pos = token.Pos;
        if (token.Kind == GuiTokenKind.String)
        {
            Next();
            return new GuiValue { Kind = GuiValueKind.String, Text = token.Text, Pos = pos };
        }

        if (token.Kind == GuiTokenKind.Open)
        {
            Next();
            List<GuiValue> items = ParseListBody(pos);
            return new GuiValue { Kind = GuiValueKind.List, Text = "", Items = items, Pos = pos };
        }

        if (token.Kind == GuiTokenKind.Word)
        {
            Next();
            return new GuiValue
            {
                Kind = IsNumericText(token.Text) ? GuiValueKind.Number : GuiValueKind.Word,
                Text = token.Text,
                Pos = pos,
            };
        }

        AddIssue(new GuiToken
        {
            Kind = GuiTokenKind.Eof,
            Text = "expected a value, found " + Describe(token),
            Pos = pos,
        });
        return null;
    }

    private List<GuiValue> ParseListBody(GuiSourcePos openPos)
    {
        var items = new List<GuiValue>();
        while (true)
        {
            GuiToken token = Peek();
            if (token.Kind == GuiTokenKind.Eof)
            {
                AddIssue(new GuiToken
                {
                    Kind = GuiTokenKind.Eof,
                    Text = "unexpected end of file: list is not closed",
                    Pos = openPos,
                });
                return items;
            }

            if (token.Kind == GuiTokenKind.Close)
            {
                Next();
                return items;
            }

            GuiValue? value = ValueFromToken();
            if (value == null)
            {
                if (ReferenceEquals(Peek(), token)) Next();
                continue;
            }

            items.Add(value);
        }
    }

    private void PushClause(List<GuiClause> siblings, GuiClause clause)
    {
        string folded = clause.Key.ToLowerInvariant();
        if (!ElseKeys.Contains(folded))
        {
            siblings.Add(clause);
            return;
        }

        GuiClause? owner = siblings.Count > 0 ? siblings[^1] : null;
        if (owner != null && IfKeys.Contains(owner.Key.ToLowerInvariant()))
        {
            owner.ElseChain.Add(clause);
            return;
        }

        AddIssue(new GuiToken
        {
            Kind = GuiTokenKind.Word,
            Text = JsonText(clause.Key) + " does not follow an if / trigger_if; the engine rejects this",
            Pos = clause.Pos,
        });
        siblings.Add(clause);
    }

    private GuiClause? ParseClause()
    {
        GuiToken start = Peek();
        if (start.Kind == GuiTokenKind.Open)
        {
            Next();
            List<GuiClause> children = ParseStatements(start.Pos);
            return new GuiClause
            {
                Key = "",
                Operator = null,
                Value = null,
                Children = children,
                Pos = start.Pos,
            };
        }

        if (start.Kind != GuiTokenKind.Word && start.Kind != GuiTokenKind.String)
        {
            AddIssue(new GuiToken
            {
                Kind = GuiTokenKind.Eof,
                Text = "expected a key, found " + Describe(start),
                Pos = start.Pos,
            });
            Next();
            return null;
        }

        Next();
        string key = start.Text;
        GuiToken opToken = Peek();
        if (opToken.Kind != GuiTokenKind.Operator || !Operators.Contains(opToken.Text))
        {
            AddIssue(new GuiToken
            {
                Kind = GuiTokenKind.Eof,
                Text = "expected an operator after key " + JsonText(key) + ", found " + Describe(opToken),
                Pos = opToken.Pos,
            });
            if (opToken.Kind != GuiTokenKind.Eof && opToken.Kind != GuiTokenKind.Close) Next();
            return null;
        }

        Next();
        string op = opToken.Text;
        GuiToken rhs = Peek();

        if (rhs.Kind == GuiTokenKind.Open)
        {
            Next();
            GuiToken first = Peek();
            if (first.Kind == GuiTokenKind.Close)
            {
                Next();
                return new GuiClause
                {
                    Key = key,
                    Operator = op,
                    Value = null,
                    Children = new List<GuiClause>(),
                    Composition = CompositionFor(key),
                    Pos = start.Pos,
                };
            }

            GuiToken second = Peek(1);
            if ((first.Kind == GuiTokenKind.Word || first.Kind == GuiTokenKind.String) &&
                second.Kind == GuiTokenKind.Operator)
            {
                List<GuiClause> children = ParseStatements(rhs.Pos);
                return new GuiClause
                {
                    Key = key,
                    Operator = op,
                    Value = null,
                    Children = children,
                    Composition = CompositionFor(key),
                    Pos = start.Pos,
                };
            }

            List<GuiValue> items = ParseListBody(rhs.Pos);
            return new GuiClause
            {
                Key = key,
                Operator = op,
                Value = new GuiValue { Kind = GuiValueKind.List, Text = "", Items = items, Pos = rhs.Pos },
                Children = new List<GuiClause>(),
                Composition = CompositionFor(key),
                Pos = start.Pos,
            };
        }

        if (rhs.Kind == GuiTokenKind.Close || rhs.Kind == GuiTokenKind.Eof)
        {
            AddIssue(new GuiToken
            {
                Kind = GuiTokenKind.Eof,
                Text = "operator '" + op + "' for " + JsonText(key) + " has no value",
                Pos = rhs.Pos,
            });
            return new GuiClause
            {
                Key = key,
                Operator = op,
                Value = null,
                Children = new List<GuiClause>(),
                Composition = CompositionFor(key),
                Pos = start.Pos,
            };
        }

        GuiValue? value = ValueFromToken();
        return new GuiClause
        {
            Key = key,
            Operator = op,
            Value = value,
            Children = new List<GuiClause>(),
            Composition = CompositionFor(key),
            Pos = start.Pos,
        };
    }

    private List<GuiClause> ParseStatements(GuiSourcePos openPos)
    {
        var clauses = new List<GuiClause>();
        while (true)
        {
            GuiToken token = Peek();
            if (token.Kind == GuiTokenKind.Eof)
            {
                AddIssue(new GuiToken
                {
                    Kind = GuiTokenKind.Eof,
                    Text = "unexpected end of file: block is not closed",
                    Pos = openPos,
                });
                return clauses;
            }

            if (token.Kind == GuiTokenKind.Close)
            {
                Next();
                return clauses;
            }

            int before = _cursor.Index;
            GuiClause? clause = ParseClause();
            if (clause != null) PushClause(clauses, clause);
            if (_cursor.Index == before) Next();
        }
    }

    public static (List<GuiClause> Clauses, List<GuiToken> Issues) Parse(string text)
    {
        (List<GuiToken> tokens, List<GuiToken> lexIssues) = Tokenize(text);
        var parser = new GuiParser(tokens, lexIssues);
        while (parser.Peek().Kind != GuiTokenKind.Eof)
        {
            if (parser.Peek().Kind == GuiTokenKind.Close)
            {
                GuiToken token = parser.Next();
                parser.AddIssue(new GuiToken
                {
                    Kind = GuiTokenKind.Close,
                    Text = "unexpected '}' at file level",
                    Pos = token.Pos,
                });
                continue;
            }

            int before = parser._cursor.Index;
            GuiClause? clause = parser.ParseClause();
            if (clause != null) parser.PushClause(parser._clauses, clause);
            if (parser._cursor.Index == before) parser.Next();
        }

        return (parser._clauses, parser._issueTokens);
    }
}

public static class GuiBindingsCensus
{
    private static readonly UTF8Encoding StrictUtf8 = new(false, true);
    private static readonly UTF8Encoding PlainUtf8 = new(false);

    private static string DecodeScriptBytes(byte[] bytes)
    {
        ReadOnlySpan<byte> span = bytes;
        if (span.Length >= 3 && span[0] == 0xEF && span[1] == 0xBB && span[2] == 0xBF)
        {
            span = span.Slice(3);
        }

        try
        {
            return StrictUtf8.GetString(span);
        }
        catch (DecoderFallbackException)
        {
            return DecodeWindows1252(span);
        }
    }

    private static string DecodeWindows1252(ReadOnlySpan<byte> bytes)
    {
        var builder = new StringBuilder(bytes.Length);
        foreach (byte value in bytes)
        {
            if (value < 0x80)
            {
                builder.Append((char)value);
            }
            else if (value < 0xA0)
            {
                builder.Append(value switch
                {
                    0x80 => '\u20AC', 0x82 => '\u201A', 0x83 => '\u0192', 0x84 => '\u201E',
                    0x85 => '\u2026', 0x86 => '\u2020', 0x87 => '\u2021', 0x88 => '\u02C6',
                    0x89 => '\u2030', 0x8A => '\u0160', 0x8B => '\u2039', 0x8C => '\u0152',
                    0x8E => '\u017D', 0x91 => '\u2018', 0x92 => '\u2019', 0x93 => '\u201C',
                    0x94 => '\u201D', 0x95 => '\u2022', 0x96 => '\u2013', 0x97 => '\u2014',
                    0x98 => '\u02DC', 0x99 => '\u2122', 0x9A => '\u0161', 0x9B => '\u203A',
                    0x9C => '\u0153', 0x9E => '\u017E', 0x9F => '\u0178',
                    _ => '\uFFFD',
                });
            }
            else
            {
                builder.Append((char)value);
            }
        }

        return builder.ToString();
    }

    private static bool IsBindingProperty(string key)
    {
        string lower = key.ToLowerInvariant();
        return lower == "shortcut" || lower == "priority_shortcut";
    }

    private static bool IsWindowType(GuiClause clause)
    {
        return clause.Key.ToLowerInvariant() == "windowtype";
    }

    private static string PropertyText(GuiClause element, string key)
    {
        string found = "";
        foreach (GuiClause child in element.Children)
        {
            if (child.Key.ToLowerInvariant() != key) continue;
            if (child.Value == null) continue;
            string text = child.Value.Text;
            if (text != "") found = text;
        }

        return found;
    }

    private static void Collect(
        List<GuiClause> elements,
        string file,
        string source,
        List<string> windowPath,
        List<string> containerPath,
        BindingCensus census)
    {
        foreach (GuiClause element in elements)
        {
            bool isWindow = IsWindowType(element);
            string name = PropertyText(element, "name");
            if (isWindow)
            {
                census.WindowBlocks += 1;
            }

            foreach (GuiClause child in element.Children)
            {
                if (!IsBindingProperty(child.Key)) continue;
                string key = child.Value == null ? "" : child.Value.Text;
                if (key == "") census.Unbound += 1;
                if (name == "") census.UnnamedBindings += 1;
                census.Bindings.Add(new CensusBinding
                {
                    Source = source,
                    File = file,
                    Window = windowPath.Count > 0 ? windowPath[^1] : "",
                    WindowPath = string.Join(" > ", windowPath),
                    Container = containerPath.Count > 0 ? containerPath[^1] : "",
                    Element = name,
                    ElementType = element.Key,
                    Property = child.Key.ToLowerInvariant(),
                    Key = key,
                    Bound = key != "",
                    Line = child.Pos.Line,
                });
            }

            List<string> childWindows = isWindow && name != "" ? Append(windowPath, name) : windowPath;
            List<string> childContainers = name != "" ? Append(containerPath, name) : containerPath;
            Collect(element.Children, file, source, childWindows, childContainers, census);
            Collect(element.ElseChain, file, source, windowPath, containerPath, census);
        }
    }

    private static List<string> Append(List<string> source, string value)
    {
        var copy = new List<string>(source.Count + 1);
        copy.AddRange(source);
        copy.Add(value);
        return copy;
    }

    private static string CsvField(string value)
    {
        if (value == "") return "";
        if (value.IndexOfAny(new[] { '"', ',', '\r', '\n' }) < 0) return value;
        return "\"" + value.Replace("\"", "\"\"") + "\"";
    }

    public static string GetInterfaceDir(string gameDir)
    {
        string full = Path.GetFullPath(gameDir);
        string combined = Path.Combine(full, "interface");
        if (Directory.Exists(combined)) return combined;
        if (Directory.Exists(full) &&
            string.Equals(Path.GetFileName(full.TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar)),
                "interface", StringComparison.OrdinalIgnoreCase))
        {
            return full;
        }

        throw new ToolException($"game folder '{gameDir}' has no interface directory");
    }

    public static BindingCensus BuildCensusFromInterface(string interfaceDir, string source = "vanilla")
    {
        if (!Directory.Exists(interfaceDir))
        {
            throw new ToolException($"interface folder '{interfaceDir}' does not exist");
        }

        var files = Directory.EnumerateFiles(interfaceDir)
            .Select(Path.GetFileName)
            .Where(name => name != null && name.EndsWith(".gui", StringComparison.OrdinalIgnoreCase))
            .Select(name => name!)
            .ToList();
        files.Sort((left, right) =>
        {
            int folded = string.CompareOrdinal(left.ToLowerInvariant(), right.ToLowerInvariant());
            return folded != 0 ? folded : string.CompareOrdinal(left, right);
        });

        var census = new BindingCensus { Files = files.Count };
        foreach (string file in files)
        {
            byte[] bytes = File.ReadAllBytes(Path.Combine(interfaceDir, file));
            string text = DecodeScriptBytes(bytes);
            (List<GuiClause> clauses, List<GuiToken> issues) = GuiParser.Parse(text);
            foreach (GuiToken issue in issues)
            {
                census.Issues.Add(new CensusParseIssue
                {
                    File = file,
                    Line = issue.Pos.Line,
                    Column = issue.Pos.Column,
                    Message = issue.Message ?? issue.Text,
                    Token = issue.Kind == GuiTokenKind.Eof ? null : issue.Text,
                });
            }

            Collect(clauses, file, source, new List<string>(), new List<string>(), census);
        }

        return census;
    }

    public static BindingCensus BuildCensusFromGame(string gameDir)
    {
        return BuildCensusFromInterface(GetInterfaceDir(gameDir));
    }

    public static string BindingsToCsv(IEnumerable<CensusBinding> bindings)
    {
        var rows = new List<string>
        {
            "source,file,window,window_path,container,element,element_type,property,key,bound,line",
        };
        foreach (CensusBinding binding in bindings)
        {
            rows.Add(string.Join(",", new[]
            {
                binding.Source,
                binding.File,
                binding.Window,
                binding.WindowPath,
                binding.Container,
                binding.Element,
                binding.ElementType,
                binding.Property,
                binding.Key,
                binding.Bound ? "yes" : "no",
                binding.Line.ToString(System.Globalization.CultureInfo.InvariantCulture),
            }.Select(CsvField)));
        }

        return string.Join("\n", rows) + "\n";
    }

    public static string RefreshCensus(string gameDir)
    {
        BindingCensus census = BuildCensusFromGame(gameDir);
        return BindingsToCsv(census.Bindings);
    }
}
