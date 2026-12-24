using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;

namespace PublicationGate;

internal sealed record Pattern(string Id, string Description, string Expression, Regex Regex);

internal static class PatternCatalog
{
    private static readonly string[] WorkerNames =
    {
        "D" + "ana",
        "C" + "ora",
        "M" + "ilo",
        "H" + "ugo",
        "A" + "mara",
        "G" + "alen",
        "S" + "oren",
        "L" + "innea",
        "N" + "ora",
        "A" + "tlas",
        "W" + "ren",
        "T" + "ess",
        "J" + "uno",
        "S" + "able",
        "T" + "ove",
        "I" + "vo",
        "M" + "aren",
        "O" + "rrin",
        "L" + "ars",
    };

    public static IReadOnlyList<Pattern> All { get; } = Build();

    // Artifact-only patterns: tracked documentation legitimately cites binary
    // addresses, so decompiled markers are checked on release payloads only.
    public static IReadOnlyList<Pattern> Artifacts { get; } = new List<Pattern>
    {
        Make("decompiled-marker", "decompiler-generated symbol name or image address in an artifact",
            @"\b(?:FUN|sub|DAT|LAB|PTR)_(?:0[xX])?[0-9a-fA-F]{6,}\b|(?<![0-9A-Za-z])0[xX]14[0-9a-fA-F]{6,}\b"),
    };

    private static IReadOnlyList<Pattern> Build()
    {
        string workerExpression = @"\b(?:" + string.Join("|", WorkerNames) + @")\b";
        string ownerToken = "g" + "ui";
        string ownerEmail = ownerToken + "borges";
        string hostToken = "g" + "29";
        IEnumerable<string> emailLocalParts = new[] { ownerToken, ownerEmail }.Concat(WorkerNames);
        string emailExpression = @"(?i)(?:\b(?:" + string.Join("|", emailLocalParts) + @")@[A-Za-z0-9.-]+\.[A-Za-z]{2,}\b|\b[A-Za-z0-9._%+-]+@(?:gmail|googlemail|hotmail|outlook|live|yahoo|icloud|protonmail|proton)\.(?:com|net|org|me|br)\b)";
        string ownerExpression =
            """(?i:copy""" + """right)\s*(?:\(c\)\s*)?(?:\d{4}\s+)?\b""" + ownerToken + """\b"""
            + """|(?i:--actor)\s+""" + ownerToken + """\b"""
            + """|(?i:author|owner|maintainer)[^\r\n]{0,32}["']""" + ownerToken + """["']"""
            + """|(?i:author|owner|maintainer|actor)["']?\s*[:=]\s*["']?""" + ownerToken + """\b"""
            + """|(?<![.\w])""" + ownerToken + """\x27s\b"""
            + """|\b""" + ownerToken + """@"""
            + """|(?i:owner|maintainer)\s+""" + ownerToken + """\b"""
            + """|(?i:written by|created by|maintained by|authored by|developed by|made by)\s+""" + ownerToken + """\b""";
        return new List<Pattern>
        {
            Make("machine-path", "absolute path to a user profile, dev drive, Steam library, personal Documents folder or HIP mod folder", """(?i:\b[A-Za-z]:[\\/]+(?:Users|dev|SteamLibrary)\b)|(?i:\b[A-Za-z]:[\\/]+Documents[\\/]+Paradox Interactive\b)|\b[A-Za-z]:[\\/][^\r\n"']{0,300}?[\\/]+HIP(?:[\\/]|_[A-Za-z0-9]+)|[\\/]HIP_[A-Za-z0-9._-]+|[\\/]mod[\\/]+HIP\b"""),
            Make("machine-name", "personal machine hostname", @"\b" + hostToken + @"\b(?!\[)"),
            Make("owner-name", "owner handle used as author, owner, actor or possessive", ownerExpression),
            Make("worker-name", "internal persona name", workerExpression),
            Make("personal-email", "personal email address", emailExpression),
            Make("card-id", "internal work item id", """\bck2-[a-z0-9]+(?:\.[0-9]+)*\b"""),
            Make("process-tracker", "issue tracker process name", """(?i)\bbeads\b"""),
            Make("process-tracker-cli", "issue tracker CLI invocation", """(?i)\bbd\s+(?:show|list|update|comment|create|close|assign|dep|edit|delete|sync|stats|ready|reopen|block|unblock|export|import|search)\b"""),
            Make("process-mode", "internal collaboration mode name", """(?i)\b(?:manager|engineer)\s+mode\b"""),
            Make("process-worker", "assistant worker role used as a process term", """(?i)\b(?:worker|workers)\s+(?:\w+\s+)?(?:\bcard|\bcards|\breport|\breports|\bcomment|\bcomments|\bname|\bnames|\bagent|\bagents|\bbead|\bbeads|\bswarm|\bmanager|\bmode|\bprompt|\btask|\btasks|\binstruction|\binstructions|\bcontract|\bpersona)\b|\b(?:worker|workers)\x27\s+(?:\bcard|\breport|\bcomment|\bname|\btask|\bbead|\bfinding|\bfindings|\boutput|\bnotes?)\b|\bas\s+a\s+worker\b(?!\s+(?:thread|process|node|pool|task))|\bworker-level\b"""),
            Make("process-card", "development-process work item noun", """(?i)\bthis\s+card\b|\bthe\s+card\s+(?:that|which|asked|carries|owns|adds|wires|ports|says|describes|requires|names|lists|satisfies|waits|tracks|changes|remains|blocks)\b|\ba\s+card\s+(?:that|which)\b|\bcard\s+ck2-[a-z0-9]|\bcard's\b|\bcard\s+(?:id|ids|owner|comment|comments|description|criteria|acceptance|report|scope|title|status|tracker|workflow)\b|\b(?:carry|carries)\s+(?:a\s+|an\s+|the\s+)?card\b|\beach\s+with\s+a\s+card\b|\b\.card\b|\bcard\s*:|\b["']card["']\s*:|<\s*card\s*>|\bdropCards\b"""),
            Make("process-coordination", "assistant coordination term", """(?i)\bswarm\b"""),
            Make("process-run-date", "internal run timestamp", """(?i)\brun\s+20\d{2}-\d{2}-\d{2}\b"""),
            Make("unshipped-path", "path to an unshipped working directory or notes tree", """(?<![A-Za-z0-9_])out[/\\]|\bdocs[/\\]findings\b|(?<![A-Za-z0-9_])app[/\\]|\bck2script\b"""),
            Make("unshipped-mod", "name of an unshipped sample mod or mod pack", """(?i)\brichcastle|\brich\s+childhood\b|\byour\s+personal\s+castle\b|\bcider"""),
            Make("unshipped-tool", "name of an unshipped development tool", """(?i)\brunprobe\b|\boracle_census\b|\bbinding_dump\b|\bco_save_probe\b|\btext_probe\b"""),
            Make("save-name", "dated personal save file name", """(?i)\b[A-Za-z0-9-]+_\d{2}_\d{2}\.ck2\b"""),
            Make("api-key", "API key or private key material", """(?i)\bsk-(?:proj-)?[A-Za-z0-9_-]{20,}\b|\b(?:sk|pk|rk)_(?:live|test)_[A-Za-z0-9]{20,}\b|\bgh[pousr]_[A-Za-z0-9]{30,}\b|\bgithub_pat_[A-Za-z0-9_]{40,}\b|\bAIza[0-9A-Za-z_-]{30,}\b|\bAKIA[0-9A-Z]{16}\b|\bxox[baprs]-[A-Za-z0-9-]{10,}\b|\bBearer\s+[A-Za-z0-9_-]{20,}\b|-----BEGIN [A-Z ]*PRIVATE KEY-----|\b(?:api[_-]?key|secret[_-]?key|access[_-]?token)\s*[:=]\s*["'][A-Za-z0-9_\-]{20,}["']"""),
        };
    }

    private static Pattern Make(string id, string description, string expression)
    {
        var options = RegexOptions.CultureInvariant | RegexOptions.Compiled;
        return new Pattern(id, description, expression, new Regex(expression, options));
    }
}
