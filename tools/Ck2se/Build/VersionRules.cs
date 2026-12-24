using System;
using System.Text.RegularExpressions;

namespace Ck2se.Build;

public static class VersionRules
{
    private static readonly Regex VersionPattern = new Regex(
        @"^[0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?([+-][0-9A-Za-z][0-9A-Za-z.+-]*)?$",
        RegexOptions.CultureInvariant);

    private static readonly Regex NumericPrefixPattern = new Regex(
        @"^([0-9]+\.[0-9]+\.[0-9]+(\.[0-9]+)?).*$",
        RegexOptions.CultureInvariant);

    public static string Validate(string raw, string source)
    {
        if (!VersionPattern.IsMatch(raw) || raw.Contains("..", StringComparison.Ordinal))
        {
            throw new BuildException(
                $"invalid version '{raw}' from {source}: use major.minor.patch with an optional .tweak or -prerelease/+build suffix " +
                "(ASCII letters, digits, dot, plus and hyphen; no path separators).");
        }

        string numeric = StripSuffix(raw);
        foreach (string component in numeric.Split('.'))
        {
            if (!long.TryParse(component, out long value) || value > 255)
            {
                throw new BuildException(
                    $"invalid version '{raw}' from {source}: numeric component '{component}' must be 0..255 for the packed plugin version.");
            }
        }

        return raw;
    }

    public static string NumericPrefix(string version)
    {
        Match match = NumericPrefixPattern.Match(version);
        return match.Success ? match.Groups[1].Value : version;
    }

    private static string StripSuffix(string version)
    {
        int cut = version.IndexOfAny(new[] { '-', '+' });
        return cut < 0 ? version : version.Substring(0, cut);
    }
}
