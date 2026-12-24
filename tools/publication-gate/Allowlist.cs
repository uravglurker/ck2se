using System;
using System.Collections.Generic;
using System.Text;
using System.Text.RegularExpressions;

namespace PublicationGate;

internal sealed record AllowlistEntry(string PatternId, string PathGlob, string Reason, Regex PathRegex);

internal static class AllowlistParser
{
    public static IReadOnlyList<AllowlistEntry> Parse(IEnumerable<string> lines, ISet<string> knownPatternIds, string sourceName)
    {
        var entries = new List<AllowlistEntry>();
        int lineNumber = 0;
        foreach (string line in lines)
        {
            lineNumber++;
            string trimmed = line.Trim();
            if (trimmed.Length == 0 || trimmed.StartsWith('#'))
            {
                continue;
            }

            string[] parts = trimmed.Split('|', 3);
            if (parts.Length != 3)
            {
                throw new FormatException($"{sourceName}:{lineNumber}: allowlist entry needs pattern-id | path-glob | reason");
            }

            string patternId = parts[0].Trim();
            string pathGlob = parts[1].Trim();
            string reason = parts[2].Trim();
            if (patternId.Length == 0 || pathGlob.Length == 0)
            {
                throw new FormatException($"{sourceName}:{lineNumber}: allowlist entry needs a pattern id and a path glob");
            }

            if (!knownPatternIds.Contains(patternId))
            {
                throw new FormatException($"{sourceName}:{lineNumber}: unknown pattern id '{patternId}'");
            }

            if (reason.Length == 0)
            {
                throw new FormatException($"{sourceName}:{lineNumber}: allowlist entry needs a reason");
            }

            entries.Add(new AllowlistEntry(patternId, pathGlob, reason, GlobToRegex(pathGlob)));
        }

        return entries;
    }

    private static Regex GlobToRegex(string glob)
    {
        string normalized = glob.Replace('\\', '/').TrimStart('/');
        var builder = new StringBuilder("^");
        for (int i = 0; i < normalized.Length; i++)
        {
            char c = normalized[i];
            if (c == '*')
            {
                if (i + 1 < normalized.Length && normalized[i + 1] == '*')
                {
                    i++;
                    if (i + 1 < normalized.Length && normalized[i + 1] == '/')
                    {
                        i++;
                        builder.Append("(?:.*/)?");
                    }
                    else
                    {
                        builder.Append(".*");
                    }
                }
                else
                {
                    builder.Append("[^/]*");
                }
            }
            else if (c == '?')
            {
                builder.Append("[^/]");
            }
            else
            {
                builder.Append(Regex.Escape(c.ToString()));
            }
        }

        builder.Append('$');
        return new Regex(builder.ToString(), RegexOptions.CultureInvariant | RegexOptions.Compiled);
    }
}
