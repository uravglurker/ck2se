using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2Net.Surface;

/// <summary>
/// The sample's own declarations against the run that registered them: the Configure segment of a
/// test-host log joined to the consts, namespace handles, decision keys and FireEvent arguments the
/// sample's C# asks for. Both sides are read from a real artifact, so a stale name on either side is
/// a difference - a hand-written list of expected names cannot go red when its copy is wrong too.
/// </summary>
internal static class SampleWitness
{
    private const string LoadPrefix = "[test-host] load mod: ";
    private const string LoadedPrefix = "[test-host] registered so far:";
    private const string EventAtPrefix = "[reg event at] ";
    private const string EventPrefix = "[reg event] ";
    private const string DecisionPrefix = "[reg decision] ";
    private const string ScopedDecisionPrefix = "[table] RegisterDecisionScoped(";
    private const string TriggerPrefix = "[reg trigger] ";
    private const string EffectPrefix = "[reg effect] ";
    private const string Refused = " refused: ";

    internal static int Run(string? sampleDirectory, string? logPath)
    {
        if (string.IsNullOrWhiteSpace(sampleDirectory) || string.IsNullOrWhiteSpace(logPath))
        {
            Console.Error.WriteLine(
                "usage: Ck2Net.Surface --sample-witness <sample dir> <test-host log of one run>");
            return 2;
        }
        if (!Directory.Exists(sampleDirectory))
        {
            Console.Error.WriteLine($"no sample directory at '{sampleDirectory}'");
            return 2;
        }
        if (!File.Exists(logPath))
        {
            Console.Error.WriteLine($"no test-host log at '{logPath}'");
            return 2;
        }

        var problems = new List<string>();
        RunFacts? facts = ReadRun(logPath, problems);
        if (facts == null)
            return Report(problems, null, null);

        var source = new SampleSource(sampleDirectory);
        source.Read(problems);

        Console.WriteLine($"sample witness: {Path.GetFileName(sampleDirectory)} against the Configure "
            + $"segment of {logPath} (line(s) {facts.Start + 1}-{facts.End + 1})");

        Compare(facts, source, problems);
        PrintWitness(facts, source);
        return Report(problems, facts, source);
    }

    private static int Report(List<string> problems, RunFacts? facts, SampleSource? source)
    {
        foreach (string problem in problems)
            Console.WriteLine("sample " + problem);
        if (problems.Count > 0)
        {
            Console.WriteLine($"sample witness: {problems.Count} problem(s)");
            return 1;
        }
        List<(string Name, int Line, string File)> fires = source!.ResolvedFires().ToList();
        int externalSites = fires.Count(fire => !source.DeclaresEventNamespace(EventNamespaceOf(fire.Name)));
        List<string> externalSpaces = fires
            .Select(fire => EventNamespaceOf(fire.Name))
            .Where(space => space.Length > 0 && !source.DeclaresEventNamespace(space))
            .Distinct(StringComparer.Ordinal)
            .OrderBy(space => space, StringComparer.Ordinal)
            .ToList();
        Console.WriteLine($"sample witness: ok - {facts!.Events.Count} event(s), "
            + $"{facts.Decisions.Count} decision(s), {facts.Triggers.Count + facts.Effects.Count} "
            + $"trigger/effect key(s), {source.Fires} fire site(s) all agree with the run");
        Console.WriteLine(externalSites == 0
            ? "sample witness: no fire names an event outside the sample's own namespaces"
            : $"sample witness: {externalSites} external fire(s) in {externalSpaces.Count} "
                + $"namespace(s) the sample registers no event in ({string.Join(", ", externalSpaces)}); "
                + "each namespace is the value of a const the sample declares; the witness did not "
                + "verify that another mod defines those events");
        return 0;
    }

    /// <summary>What one Configure call actually registered, read from the lines the harness printed.</summary>
    private sealed class RunFacts
    {
        public readonly SortedSet<string> Events = new(StringComparer.Ordinal);
        public readonly SortedSet<string> Decisions = new(StringComparer.Ordinal);
        public readonly SortedSet<string> Triggers = new(StringComparer.Ordinal);
        public readonly SortedSet<string> Effects = new(StringComparer.Ordinal);
        public readonly List<(string Name, string Reason)> RefusedEvents = new();
        public int Start;
        public int End;
    }

    private static RunFacts? ReadRun(string logPath, List<string> problems)
    {
        string[] lines = File.ReadAllLines(logPath);
        var loads = new List<int>();
        for (int index = 0; index < lines.Length; ++index)
        {
            if (lines[index].StartsWith(LoadPrefix, StringComparison.Ordinal))
                loads.Add(index);
        }
        if (loads.Count == 0)
        {
            problems.Add($"the log '{logPath}' holds no '{LoadPrefix.Trim()}' line: it is not a "
                + "test-host run");
            return null;
        }
        if (loads.Count > 1)
        {
            problems.Add($"the log '{logPath}' holds {loads.Count} mod load(s): pass the output of "
                + "one test-host invocation, not a build that ran several");
            return null;
        }

        var facts = new RunFacts { Start = loads[0] };
        int end = lines.Length;
        for (int index = loads[0] + 1; index < lines.Length; ++index)
        {
            if (lines[index].StartsWith(LoadedPrefix, StringComparison.Ordinal))
            {
                end = index;
                break;
            }
        }
        facts.End = end;

        for (int index = loads[0] + 1; index < end; ++index)
        {
            string line = lines[index];
            if (line.StartsWith(EventAtPrefix, StringComparison.Ordinal))
            {
                if (!line.EndsWith(" -> 1", StringComparison.Ordinal))
                    continue;
                facts.Events.Add(FirstToken(line.Substring(EventAtPrefix.Length)));
            }
            else if (line.StartsWith(EventPrefix, StringComparison.Ordinal))
            {
                string rest = line.Substring(EventPrefix.Length);
                int refused = rest.IndexOf(Refused, StringComparison.Ordinal);
                if (refused >= 0)
                {
                    facts.RefusedEvents.Add((rest.Substring(0, refused),
                        rest.Substring(refused + Refused.Length)));
                }
                else
                {
                    facts.Events.Add(FirstToken(rest));
                }
            }
            else if (line.StartsWith(DecisionPrefix, StringComparison.Ordinal))
            {
                facts.Decisions.Add(FirstToken(line.Substring(DecisionPrefix.Length)));
            }
            else if (line.StartsWith(ScopedDecisionPrefix, StringComparison.Ordinal))
            {
                string rest = line.Substring(ScopedDecisionPrefix.Length);
                int comma = rest.IndexOf(", section=", StringComparison.Ordinal);
                if (comma > 0)
                    facts.Decisions.Add(rest.Substring(0, comma));
            }
            else if (line.StartsWith(TriggerPrefix, StringComparison.Ordinal))
            {
                facts.Triggers.Add(FirstToken(line.Substring(TriggerPrefix.Length)));
            }
            else if (line.StartsWith(EffectPrefix, StringComparison.Ordinal))
            {
                facts.Effects.Add(FirstToken(line.Substring(EffectPrefix.Length)));
            }
        }

        return facts;
    }

    private static string FirstToken(string text)
    {
        int space = text.IndexOf(' ');
        return space < 0 ? text : text.Substring(0, space);
    }

    private static void Compare(RunFacts facts, SampleSource source, List<string> problems)
    {
        int factKeys = facts.Triggers.Count + facts.Effects.Count;
        if (facts.Events.Count == 0 && facts.Decisions.Count == 0 && factKeys == 0)
        {
            problems.Add("the Configure segment registered no event, decision, trigger or effect - "
                + "an empty run cannot witness the sample's declarations");
            return;
        }
        int sourceKeys = source.Triggers.Count + source.Effects.Count;
        if (source.Events.Count == 0 && source.Decisions.Count == 0 && sourceKeys == 0)
        {
            problems.Add("no .cs file under the sample declares an event through "
                + "net.Namespace(...).Event(ordinal, ...), a decision or a trigger/effect key");
            return;
        }
        if (source.Events.Count > 0 && source.Fires == 0)
        {
            problems.Add("declares no FireEvent site - there is nothing for the fire check to "
                + "resolve");
            return;
        }

        foreach (string declared in source.Events)
        {
            if (facts.Events.Contains(declared))
                continue;
            (string Name, string Reason)? refused = facts.RefusedEvents
                .Cast<(string Name, string Reason)?>()
                .FirstOrDefault(entry => entry!.Value.Name == declared);
            problems.Add(refused != null
                ? $"declares event '{declared}' but the run refused it: {refused.Value.Reason}"
                : $"declares event '{declared}' but the run registered no event by that name");
        }

        foreach (string registered in facts.Events)
        {
            if (!source.Events.Contains(registered))
                problems.Add($"the run registered event '{registered}' which no file under the "
                    + "sample declares");
        }

        foreach (string declared in source.Decisions)
        {
            if (!facts.Decisions.Contains(declared))
                problems.Add($"declares decision '{declared}' but the run registered no decision by "
                    + "that name");
        }
        foreach (string registered in facts.Decisions)
        {
            if (!source.Decisions.Contains(registered))
                problems.Add($"the run registered decision '{registered}' which no file under the "
                    + "sample declares");
        }

        foreach (string declared in source.Triggers)
        {
            if (!facts.Triggers.Contains(declared))
                problems.Add($"declares trigger key '{declared}' but the run accepted no trigger by "
                    + "that name");
        }
        foreach (string registered in facts.Triggers)
        {
            if (!source.Triggers.Contains(registered))
                problems.Add($"the run accepted trigger key '{registered}' which no file under the "
                    + "sample declares");
        }
        foreach (string declared in source.Effects)
        {
            if (!facts.Effects.Contains(declared))
                problems.Add($"declares effect key '{declared}' but the run accepted no effect by "
                    + "that name");
        }
        foreach (string registered in facts.Effects)
        {
            if (!source.Effects.Contains(registered))
                problems.Add($"the run accepted effect key '{registered}' which no file under the "
                    + "sample declares");
        }

        foreach ((string name, int line, string file) in source.ResolvedFires())
        {
            int dot = name.LastIndexOf('.');
            string space = dot > 0 ? name.Substring(0, dot) : "";
            bool named = dot > 0 && name.Substring(dot + 1).All(char.IsDigit);
            if (!named)
            {
                problems.Add($"fires '{name}' ({file}:{line}) - not a namespace.ordinal name, so "
                    + "no event is filed under it");
                continue;
            }
            if (source.DeclaresEventNamespace(space))
            {
                if (!facts.Events.Contains(name))
                    problems.Add($"fires '{name}' ({file}:{line}) but registered no event by that "
                        + "name");
                continue;
            }
            if (!source.DeclaresConst(space))
            {
                problems.Add($"fires '{name}' ({file}:{line}) but '{space}' is neither a namespace "
                    + "the sample registers events in nor a const string it declares - the name "
                    + "has nowhere to resolve");
            }
        }
    }

    private static string EventNamespaceOf(string name)
    {
        int dot = name.LastIndexOf('.');
        return dot > 0 ? name.Substring(0, dot) : "";
    }

    /// <summary>What the sample's C# declares: consts, handles, keys and fire arguments, read the way the compiler reads them.</summary>
    private sealed class SampleSource
    {
        internal sealed class FileText
        {
            public string Path = "";
            public string Text = "";
            public readonly List<ClassSpan> Classes = new();
            public readonly List<MethodSpan> Methods = new();
        }

        internal sealed class ClassSpan
        {
            public string Name = "";
            public int Start;
            public int End;
            public FileText File = null!;
        }

        internal sealed class MethodSpan
        {
            public string Name = "";
            public string[] Parameters = Array.Empty<string>();
            public int DeclarationStart;
            public int BodyStart;
            public int BodyEnd;
            public ClassSpan? Owner;
        }

        private sealed class ConstDef
        {
            public string Class = "";
            public string Name = "";
            public string Value = "";
        }

        private sealed class FireSite
        {
            public string Expression = "";
            public int Line;
            public ClassSpan? Owner;
            public MethodSpan? Method;
            public FileText File = null!;
        }

        private static readonly IReadOnlyDictionary<string, string> NoBindings =
            new Dictionary<string, string>();

        private readonly string _root;
        private readonly List<FileText> _files = new();
        private readonly List<ConstDef> _consts = new();
        private readonly List<ConstDef> _eventFields = new();
        private readonly List<FireSite> _fires = new();
        private readonly Dictionary<FireSite, List<Dictionary<string, string>>> _callBindings = new();
        private readonly HashSet<string> _attributionReported = new(StringComparer.Ordinal);
        private Dictionary<string, List<string>>? _declarationOwners;

        public readonly SortedSet<string> Events = new(StringComparer.Ordinal);
        public readonly SortedSet<string> Decisions = new(StringComparer.Ordinal);
        public readonly SortedSet<string> Triggers = new(StringComparer.Ordinal);
        public readonly SortedSet<string> Effects = new(StringComparer.Ordinal);
        public int Fires => _fires.Count;

        public bool DeclaresEventNamespace(string space) =>
            Events.Any(name => EventNamespaceOf(name) == space);

        public bool DeclaresConst(string value) =>
            _consts.Any(definition => definition.Value == value);

        public SampleSource(string root) => _root = root;

        public void Read(List<string> problems)
        {
            string[] paths = Directory.GetFiles(_root, "*.cs", SearchOption.AllDirectories);
            Array.Sort(paths, StringComparer.Ordinal);
            foreach (string path in paths)
            {
                string parts = Path.GetRelativePath(_root, path);
                if (parts.Split(Path.DirectorySeparatorChar).Any(part => part == "bin" || part == "obj"))
                    continue;
                var file = new FileText
                {
                    Path = parts.Replace('\\', '/'),
                    Text = StripComments(File.ReadAllText(path)),
                };
                file.Classes.AddRange(ReadClasses(file));
                file.Methods.AddRange(ReadMethods(file));
                _files.Add(file);
            }

            foreach (FileText file in _files)
            {
                ReadConsts(file);
                ReadNamespaces(file, problems);
                ReadKeys(file);
                ReadFires(file);
            }

            ResolveFires(problems);
        }

        private static string StripComments(string text)
        {
            var builder = new StringBuilder(text.Length);
            bool line = false, block = false, quote = false, character = false, verbatim = false;
            for (int index = 0; index < text.Length; ++index)
            {
                char current = text[index];
                if (line)
                {
                    if (current == '\n')
                    {
                        line = false;
                        builder.Append(current);
                    }
                    else
                    {
                        builder.Append(' ');
                    }
                    continue;
                }
                if (block)
                {
                    if (current == '*' && index + 1 < text.Length && text[index + 1] == '/')
                    {
                        block = false;
                        builder.Append("  ");
                        ++index;
                    }
                    else
                    {
                        builder.Append(current == '\n' ? '\n' : ' ');
                    }
                    continue;
                }
                if (quote)
                {
                    builder.Append(current);
                    if (verbatim)
                    {
                        if (current == '"')
                        {
                            if (index + 1 < text.Length && text[index + 1] == '"')
                            {
                                builder.Append('"');
                                ++index;
                            }
                            else
                            {
                                quote = false;
                                verbatim = false;
                            }
                        }
                    }
                    else if (current == '\\' && index + 1 < text.Length)
                    {
                        builder.Append(text[index + 1]);
                        ++index;
                    }
                    else if (current == '"')
                    {
                        quote = false;
                    }
                    continue;
                }
                if (character)
                {
                    builder.Append(current);
                    if (current == '\\' && index + 1 < text.Length)
                    {
                        builder.Append(text[index + 1]);
                        ++index;
                    }
                    else if (current == '\'')
                    {
                        character = false;
                    }
                    continue;
                }
                if (current == '/' && index + 1 < text.Length && text[index + 1] == '/')
                {
                    line = true;
                    builder.Append("  ");
                    ++index;
                    continue;
                }
                if (current == '/' && index + 1 < text.Length && text[index + 1] == '*')
                {
                    block = true;
                    builder.Append("  ");
                    ++index;
                    continue;
                }
                if (current == '@' && index + 1 < text.Length && text[index + 1] == '"')
                {
                    quote = true;
                    verbatim = true;
                    builder.Append("@\"");
                    ++index;
                    continue;
                }
                if (current == '"')
                {
                    quote = true;
                    builder.Append(current);
                    continue;
                }
                if (current == '\'')
                {
                    character = true;
                    builder.Append(current);
                    continue;
                }
                builder.Append(current);
            }
            return builder.ToString();
        }

        private static List<ClassSpan> ReadClasses(FileText file)
        {
            var spans = new List<ClassSpan>();
            foreach (Match match in Regex.Matches(file.Text, @"\bclass\s+([A-Za-z_]\w*)"))
            {
                int open = file.Text.IndexOf('{', match.Index + match.Length);
                if (open < 0)
                    continue;
                int close = FindBlockEnd(file.Text, open);
                if (close < 0)
                    continue;
                spans.Add(new ClassSpan
                {
                    Name = match.Groups[1].Value,
                    Start = open,
                    End = close,
                    File = file,
                });
            }
            return spans;
        }

        private static List<MethodSpan> ReadMethods(FileText file)
        {
            var spans = new List<MethodSpan>();
            var pattern = new Regex(
                @"\b(?:public|private|internal|protected)\s+(?:static\s+)?(?:unsafe\s+)?"
                + @"[\w<>\[\],\.\?]+\s+([A-Za-z_]\w*)\s*\(([^)]*)\)\s*\{");
            foreach (Match match in pattern.Matches(file.Text))
            {
                int open = match.Index + match.Length - 1;
                int close = FindBlockEnd(file.Text, open);
                if (close < 0)
                    continue;
                var parameters = new List<string>();
                foreach (string raw in SplitTopLevel(match.Groups[2].Value, ','))
                {
                    Match last = Regex.Match(raw, @"([A-Za-z_]\w*)\s*$");
                    if (last.Success)
                        parameters.Add(last.Groups[1].Value);
                }
                spans.Add(new MethodSpan
                {
                    Name = match.Groups[1].Value,
                    Parameters = parameters.ToArray(),
                    DeclarationStart = match.Index,
                    BodyStart = open,
                    BodyEnd = close,
                    Owner = InnermostClass(file.Classes, match.Index),
                });
            }
            return spans;
        }

        private void ReadConsts(FileText file)
        {
            foreach (Match match in Regex.Matches(file.Text,
                         @"\bconst\s+string\s+([A-Za-z_]\w*)\s*=\s*""([^""]*)"""))
            {
                _consts.Add(new ConstDef
                {
                    Class = InnermostClass(file.Classes, match.Index)?.Name ?? "",
                    Name = match.Groups[1].Value,
                    Value = match.Groups[2].Value,
                });
            }
        }

        private void ReadNamespaces(FileText file, List<string> problems)
        {
            var handles = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (Match match in Regex.Matches(file.Text,
                         @"([A-Za-z_]\w*)\s*=\s*net\.Namespace\(\s*([^)]*)\)"))
            {
                string expression = match.Groups[2].Value.Trim();
                if (!TryEvaluate(expression, InnermostClass(file.Classes, match.Index), NoBindings,
                        out string name))
                {
                    problems.Add($"cannot read the namespace '{expression}' at {file.Path}:"
                        + $"{LineAt(file.Text, match.Index)} through the sample's consts");
                    continue;
                }
                handles[match.Groups[1].Value] = name;
            }

            foreach (Match match in Regex.Matches(file.Text, @"([A-Za-z_]\w*)\.Event\(\s*(\d+)\s*,"))
            {
                string handle = match.Groups[1].Value;
                if (handle == "net")
                    continue;
                if (!handles.TryGetValue(handle, out string? space))
                {
                    problems.Add($"cannot read the namespace behind '{handle}' at {file.Path}:"
                        + $"{LineAt(file.Text, match.Index)}: no net.Namespace assignment in the file");
                    continue;
                }
                Events.Add(space + "." + match.Groups[2].Value);
            }
            foreach (Match match in Regex.Matches(file.Text,
                         @"\b([A-Za-z_]\w*)\s*=\s*([A-Za-z_]\w*)\s*\.\s*Event\(\s*(\d+)\s*,"))
            {
                string handle = match.Groups[2].Value;
                if (!handles.TryGetValue(handle, out string? space))
                    continue;
                _eventFields.Add(new ConstDef
                {
                    Class = InnermostClass(file.Classes, match.Index)?.Name ?? "",
                    Name = match.Groups[1].Value,
                    Value = space + "." + match.Groups[3].Value,
                });
            }
            foreach (Match match in Regex.Matches(file.Text, @"net\.Event\(\s*""([^""]+)"""))
                Events.Add(match.Groups[1].Value);
        }

        private void ReadKeys(FileText file)
        {
            foreach (Match match in Regex.Matches(file.Text, @"net\.Decision\(\s*""([^""]+)"""))
                Decisions.Add(match.Groups[1].Value);
            foreach (Match match in Regex.Matches(file.Text, @"net\.Trigger\(\s*""([^""]+)"""))
                Triggers.Add(match.Groups[1].Value);
            foreach (Match match in Regex.Matches(file.Text, @"net\.Effect\(\s*""([^""]+)"""))
                Effects.Add(match.Groups[1].Value);
        }

        private void ReadFires(FileText file)
        {
            foreach (Match match in Regex.Matches(file.Text, @"\bFireEvent\s*\("))
            {
                // A declaration (a sample-local helper named FireEvent) is not a call site.
                if (InDeclaration(file.Methods, match.Index))
                    continue;
                int open = match.Index + match.Length - 1;
                List<string>? arguments = TextInside(file.Text, open);
                if (arguments == null || arguments.Count == 0)
                    continue;
                _fires.Add(new FireSite
                {
                    Expression = arguments[0].Trim(),
                    Line = LineAt(file.Text, match.Index),
                    Owner = InnermostClass(file.Classes, match.Index),
                    Method = InnermostMethod(file.Methods, match.Index),
                    File = file,
                });
            }
        }

        private void ResolveFires(List<string> problems)
        {
            foreach (FireSite site in _fires)
            {
                if (!DependsOnParameter(site))
                {
                    if (!TryEvaluate(site.Expression, site.Owner, NoBindings, out _))
                    {
                        problems.Add($"fires {site.Expression} at {site.File.Path}:{site.Line} and "
                            + "the witness cannot resolve it through the sample's consts");
                    }
                    continue;
                }

                List<Dictionary<string, string>> bindings = CallBindings(site, problems);
                _callBindings[site] = bindings;
                if (bindings.Count == 0)
                {
                    problems.Add($"fires {site.Expression} at {site.File.Path}:{site.Line} through "
                        + $"{site.Method!.Name}, and no call site anywhere in the sample binds the "
                        + "parameter to a literal the witness can read");
                }
                foreach (Dictionary<string, string> bound in bindings)
                {
                    if (!TryEvaluate(site.Expression, site.Owner, bound, out _))
                    {
                        problems.Add($"fires {site.Expression} at {site.File.Path}:{site.Line} and "
                            + "the witness cannot resolve it through the sample's consts");
                    }
                }
            }
        }

        private static bool DependsOnParameter(FireSite site) =>
            site.Method != null && site.Method.Parameters.Any(parameter =>
                Regex.IsMatch(site.Expression, @"\b" + Regex.Escape(parameter) + @"\b"));

        /// <summary>
        /// The call sites of a fire whose name comes from a method parameter: every file is
        /// searched, and a call binds only where the compiler would agree it is this method - the
        /// caller is the declaring class, the call is written Class.Method(...), or one class
        /// declares the name. Anything else is a finding, never a silent miss.
        /// </summary>
        private List<Dictionary<string, string>> CallBindings(FireSite site, List<string> problems)
        {
            MethodSpan method = site.Method!;
            List<string> owners = DeclarationOwners(method.Name);
            var result = new List<Dictionary<string, string>>();
            foreach (FileText file in _files)
            {
                foreach (Match call in Regex.Matches(file.Text,
                             @"\b" + Regex.Escape(method.Name) + @"\s*\("))
                {
                    if (InDeclaration(file.Methods, call.Index))
                        continue;
                    ClassSpan? caller = InnermostClass(file.Classes, call.Index);
                    bool sameClass = caller != null && caller.Name == method.Owner?.Name;
                    bool qualified = QualifiedBy(file.Text, call.Index, method.Owner?.Name);
                    if (!sameClass && !qualified)
                    {
                        // A call inside a class that declares the same name binds to that class's
                        // method, not to this one.
                        if (caller != null && owners.Contains(caller.Name))
                            continue;
                        if (owners.Count > 1)
                        {
                            string where = $"{file.Path}:{LineAt(file.Text, call.Index)}";
                            if (_attributionReported.Add(where))
                            {
                                problems.Add($"cannot tell which {method.Name} the call at {where} "
                                    + $"binds to - {string.Join(" and ", owners)} both declare it; "
                                    + "qualify the call with the class");
                            }
                            continue;
                        }
                    }
                    int open = call.Index + call.Length - 1;
                    List<string>? list = TextInside(file.Text, open);
                    if (list == null || list.Count != method.Parameters.Length)
                        continue;
                    var bindings = new Dictionary<string, string>(StringComparer.Ordinal);
                    for (int index = 0; index < list.Count; ++index)
                    {
                        string argument = list[index].Trim();
                        bindings[method.Parameters[index]] =
                            TryEvaluate(argument, method.Owner, NoBindings, out string value)
                                ? value
                                : argument;
                    }
                    result.Add(bindings);
                }
            }
            return result;
        }

        private List<string> DeclarationOwners(string name)
        {
            if (_declarationOwners == null)
            {
                var owners = new Dictionary<string, List<string>>(StringComparer.Ordinal);
                foreach (FileText file in _files)
                {
                    foreach (MethodSpan method in file.Methods)
                    {
                        if (!owners.TryGetValue(method.Name, out List<string>? list))
                        {
                            list = new List<string>();
                            owners[method.Name] = list;
                        }
                        string owner = method.Owner?.Name ?? file.Path;
                        if (!list.Contains(owner))
                            list.Add(owner);
                    }
                }
                _declarationOwners = owners;
            }
            return _declarationOwners.TryGetValue(name, out List<string>? found)
                ? found
                : new List<string>();
        }

        private static bool QualifiedBy(string text, int index, string? ownerName)
        {
            if (ownerName == null)
                return false;
            int cursor = index - 1;
            while (cursor >= 0 && char.IsWhiteSpace(text[cursor]))
                --cursor;
            if (cursor < 0 || text[cursor] != '.')
                return false;
            --cursor;
            int end = cursor + 1;
            while (cursor >= 0 && (char.IsLetterOrDigit(text[cursor]) || text[cursor] == '_'))
                --cursor;
            return text.Substring(cursor + 1, end - cursor - 1) == ownerName;
        }

        private static bool InDeclaration(List<MethodSpan> methods, int offset)
        {
            foreach (MethodSpan method in methods)
            {
                if (offset >= method.DeclarationStart && offset < method.BodyStart)
                    return true;
            }
            return false;
        }

        /// <summary>Every name a fire resolves to, one per call site, with the line it is written on.</summary>
        public IEnumerable<(string Name, int Line, string File)> ResolvedFires()
        {
            foreach (FireSite site in _fires)
            {
                if (!DependsOnParameter(site))
                {
                    if (TryEvaluate(site.Expression, site.Owner, NoBindings, out string direct))
                        yield return (direct, site.Line, site.File.Path);
                    continue;
                }
                if (!_callBindings.TryGetValue(site, out List<Dictionary<string, string>>? bindings))
                    continue;
                foreach (Dictionary<string, string> bound in bindings)
                {
                    if (TryEvaluate(site.Expression, site.Owner, bound, out string name))
                        yield return (name, site.Line, site.File.Path);
                }
            }
        }

        private bool TryEvaluate(string expression, ClassSpan? owner,
            IReadOnlyDictionary<string, string> bindings, out string value)
        {
            value = "";
            List<string> parts = SplitTopLevel(expression, '+');
            var builder = new StringBuilder();
            foreach (string raw in parts)
            {
                string part = raw.Trim();
                if (part.Length == 0)
                    return false;
                if (TryLiteral(part, out string literal))
                {
                    builder.Append(literal);
                    continue;
                }
                if (part.StartsWith("EventNames.At(", StringComparison.Ordinal) && part.EndsWith(')'))
                {
                    string inner = part.Substring("EventNames.At(".Length,
                        part.Length - "EventNames.At(".Length - 1);
                    List<string> arguments = SplitTopLevel(inner, ',');
                    if (arguments.Count != 2
                        || !TryEvaluate(arguments[0], owner, bindings, out string space)
                        || !TryEvaluate(arguments[1], owner, bindings, out string ordinal))
                        return false;
                    builder.Append(space).Append('.').Append(ordinal);
                    continue;
                }
                if (TryResolve(part, owner, bindings, out string resolved))
                {
                    builder.Append(resolved);
                    continue;
                }
                return false;
            }
            value = builder.ToString();
            return true;
        }

        private static bool TryLiteral(string part, out string value)
        {
            value = "";
            if (part.Length >= 2 && part[0] == '"' && part[^1] == '"')
            {
                value = part.Substring(1, part.Length - 2).Replace("\\\"", "\"").Replace("\\\\", "\\");
                return true;
            }
            if (part.All(c => char.IsDigit(c) || c == '-') && part.Any(char.IsDigit))
            {
                value = part;
                return true;
            }
            return false;
        }

        private bool TryResolve(string identifier, ClassSpan? owner,
            IReadOnlyDictionary<string, string> bindings, out string value)
        {
            value = "";
            if (bindings.TryGetValue(identifier, out string? bound))
            {
                value = bound;
                return true;
            }

            string className = "";
            string constName = identifier;
            int dot = identifier.LastIndexOf('.');
            if (dot > 0)
            {
                className = identifier.Substring(0, dot);
                className = className.Substring(className.LastIndexOf('.') + 1);
                constName = identifier.Substring(dot + 1);
            }

            if (className.Length > 0)
                return FindConst(className, constName, out value);
            if (owner != null && FindConst(owner.Name, constName, out value))
                return true;
            List<ConstDef> matches = _consts.Concat(_eventFields)
                .Where(c => c.Name == constName)
                .ToList();
            if (matches.Count == 1)
            {
                value = matches[0].Value;
                return true;
            }
            return false;
        }

        private bool FindConst(string className, string name, out string value)
        {
            List<ConstDef> matches = _consts.Concat(_eventFields)
                .Where(c => c.Class == className && c.Name == name)
                .ToList();
            value = matches.Count > 0 ? matches[0].Value : "";
            return matches.Count > 0;
        }
    }

    private static int FindBlockEnd(string text, int open)
    {
        int depth = 0;
        for (int index = open; index < text.Length; ++index)
        {
            char current = text[index];
            if (current == '"')
            {
                ++index;
                while (index < text.Length && text[index] != '"')
                {
                    if (text[index] == '\\')
                        ++index;
                    ++index;
                }
                continue;
            }
            if (current == '{')
            {
                ++depth;
            }
            else if (current == '}')
            {
                --depth;
                if (depth == 0)
                    return index;
            }
        }
        return -1;
    }

    private static SampleSource.ClassSpan? InnermostClass(List<SampleSource.ClassSpan> spans,
        int offset)
    {
        SampleSource.ClassSpan? found = null;
        foreach (SampleSource.ClassSpan span in spans)
        {
            if (span.Start <= offset && offset <= span.End
                && (found == null || span.End - span.Start < found.End - found.Start))
                found = span;
        }
        return found;
    }

    private static SampleSource.MethodSpan? InnermostMethod(List<SampleSource.MethodSpan> spans,
        int offset)
    {
        SampleSource.MethodSpan? found = null;
        foreach (SampleSource.MethodSpan span in spans)
        {
            if (span.BodyStart < offset && offset < span.BodyEnd
                && (found == null || span.BodyEnd - span.BodyStart < found.BodyEnd - found.BodyStart))
                found = span;
        }
        return found;
    }

    private static int LineAt(string text, int offset)
    {
        int line = 1;
        for (int index = 0; index < offset && index < text.Length; ++index)
        {
            if (text[index] == '\n')
                ++line;
        }
        return line;
    }

    private static List<string>? TextInside(string text, int open)
    {
        if (open < 0 || open >= text.Length || text[open] != '(')
            return null;
        int depth = 0;
        for (int index = open; index < text.Length; ++index)
        {
            char current = text[index];
            if (current == '"')
            {
                ++index;
                while (index < text.Length && text[index] != '"')
                {
                    if (text[index] == '\\')
                        ++index;
                    ++index;
                }
                continue;
            }
            if (current == '(')
            {
                ++depth;
            }
            else if (current == ')')
            {
                --depth;
                if (depth == 0)
                    return SplitTopLevel(text.Substring(open + 1, index - open - 1), ',');
            }
        }
        return null;
    }

    private static List<string> SplitTopLevel(string text, char separator)
    {
        var parts = new List<string>();
        int depth = 0;
        int start = 0;
        for (int index = 0; index < text.Length; ++index)
        {
            char current = text[index];
            if (current == '"')
            {
                ++index;
                while (index < text.Length && text[index] != '"')
                {
                    if (text[index] == '\\')
                        ++index;
                    ++index;
                }
                continue;
            }
            if (current == '(' || current == '{')
            {
                ++depth;
            }
            else if (current == ')' || current == '}')
            {
                --depth;
            }
            else if (current == separator && depth == 0)
            {
                parts.Add(text.Substring(start, index - start));
                start = index + 1;
            }
        }
        parts.Add(text.Substring(start));
        return parts;
    }

    private static void PrintWitness(RunFacts facts, SampleSource source)
    {
        Console.WriteLine($"[sample] events ({facts.Events.Count}):");
        foreach (var group in facts.Events
                     .GroupBy(EventNamespaceOf)
                     .OrderBy(group => group.Key, StringComparer.Ordinal))
        {
            var names = group
                .OrderBy(name => int.Parse(name.Substring(name.LastIndexOf('.') + 1)))
                .ToList();
            foreach (string line in Wrap(names, " "))
                Console.WriteLine("[sample]   " + line);
        }

        Console.WriteLine($"[sample] decisions ({facts.Decisions.Count}):");
        foreach (string line in Wrap(facts.Decisions, ", "))
            Console.WriteLine("[sample]   " + line);

        int keys = facts.Triggers.Count + facts.Effects.Count;
        Console.WriteLine($"[sample] trigger/effect keys ({keys}):"
            + (keys == 0
                ? " none declared by the sample"
                : " " + string.Join(", ", facts.Triggers.Concat(facts.Effects))));

        List<(string Name, int Line, string File)> resolved = source.ResolvedFires().ToList();
        var fires = resolved
            .GroupBy(fire => fire.Name)
            .OrderBy(group => group.Key, StringComparer.Ordinal)
            .ToList();
        var inside = new List<string>();
        var outside = new List<string>();
        var outsideSpaces = new SortedSet<string>(StringComparer.Ordinal);
        int outsideSites = 0;
        var unverified = new List<string>();
        var unverifiedSpaces = new SortedSet<string>(StringComparer.Ordinal);
        int unverifiedSites = 0;
        foreach (var group in fires)
        {
            string space = EventNamespaceOf(group.Key);
            string entry = $"{group.Key} x{group.Count()} ({group.First().File}:{group.First().Line})";
            if (source.DeclaresEventNamespace(space))
            {
                inside.Add(entry);
                continue;
            }
            if (source.DeclaresConst(space))
            {
                outside.Add(entry);
                outsideSites += group.Count();
                outsideSpaces.Add(space);
                continue;
            }
            // The same DeclaresConst check the failure uses: a namespace that is not a const is
            // never described as one, even though the problem line follows.
            unverified.Add(entry);
            unverifiedSites += group.Count();
            unverifiedSpaces.Add(space);
        }
        string header = $"[sample] fires ({source.Fires} site(s), {fires.Count} name(s), "
            + $"{outsideSites} external";
        if (unverifiedSites > 0)
            header += $", {unverifiedSites} unverified";
        Console.WriteLine(header + "):");
        foreach (string line in Wrap(inside, ", "))
            Console.WriteLine("[sample]   " + line);
        if (outside.Count > 0)
        {
            Console.WriteLine($"[sample]   external ({outsideSites} fire(s) in "
                + $"{outsideSpaces.Count} namespace(s): {string.Join(", ", outsideSpaces)}) - each "
                + "namespace is the value of a const the sample declares, so the name is the "
                + "sample's own; the witness did not verify that another mod defines the event:");
            foreach (string line in Wrap(outside, ", "))
                Console.WriteLine("[sample]   " + line);
        }
        if (unverified.Count > 0)
        {
            Console.WriteLine($"[sample]   unverified ({unverifiedSites} fire(s) in "
                + $"{unverifiedSpaces.Count} namespace(s): {string.Join(", ", unverifiedSpaces)}) - "
                + "not a namespace the sample registers events in and not a const string it "
                + "declares:");
            foreach (string line in Wrap(unverified, ", "))
                Console.WriteLine("[sample]   " + line);
        }
    }

    private static IEnumerable<string> Wrap(IEnumerable<string> items, string separator)
    {
        const int Width = 100;
        var line = new StringBuilder();
        foreach (string item in items)
        {
            int extra = line.Length == 0 ? item.Length : separator.Length + item.Length;
            if (line.Length > 0 && line.Length + extra > Width)
            {
                yield return line.ToString();
                line.Clear();
            }
            if (line.Length > 0)
                line.Append(separator);
            line.Append(item);
        }
        if (line.Length > 0)
            yield return line.ToString();
    }
}
