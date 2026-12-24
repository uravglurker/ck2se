using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public sealed class ToolException : Exception
{
    public ToolException(string message) : base(message)
    {
    }
}

public static class ToolCommon
{
    public const string Command = "dotnet tools/Ck2se/Tools/bin/Release/net10.0/Ck2se.Tools.dll";

    private static readonly UTF8Encoding Utf8 = new UTF8Encoding(false);

    public static string CommandLine(string command)
    {
        return Command + " " + command;
    }

    public static string ReadText(string path)
    {
        return Utf8.GetString(File.ReadAllBytes(path));
    }

    public static void WriteText(string path, string text)
    {
        string? directory = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(directory))
        {
            Directory.CreateDirectory(directory);
        }

        File.WriteAllBytes(path, Utf8.GetBytes(text));
    }

    public static string Sha256Hex(string text)
    {
        byte[] hash = SHA256.HashData(Utf8.GetBytes(text));
        return Convert.ToHexString(hash).ToLowerInvariant();
    }

    public static string RelativeSlash(string root, string path)
    {
        return Path.GetRelativePath(root, path).Replace('\\', '/');
    }

    public static string FindRepoRoot()
    {
        foreach (string start in new[] { AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
        {
            DirectoryInfo? current = new DirectoryInfo(Path.GetFullPath(start));
            while (current is not null)
            {
                if (Directory.Exists(Path.Combine(current.FullName, "ck2net", "gen")) &&
                    File.Exists(Path.Combine(current.FullName, "ck2al", "gen", "out", "ck2al-manifest.csv")))
                {
                    return current.FullName;
                }

                current = current.Parent;
            }
        }

        throw new ToolException("cannot locate the repository root from the tool location or the working directory");
    }

    public static string TrimText(string value)
    {
        return value.Trim();
    }

    public static double JsNumber(string text)
    {
        string s = text.Trim();
        if (s.Length == 0)
        {
            return 0;
        }

        if (s == "Infinity" || s == "+Infinity")
        {
            return double.PositiveInfinity;
        }

        if (s == "-Infinity")
        {
            return double.NegativeInfinity;
        }

        if (Regex.IsMatch(s, "^0[xX][0-9a-fA-F]+$"))
        {
            string digits = s.Substring(2).TrimStart('0');
            if (digits.Length == 0)
            {
                return 0;
            }

            double value = 0;
            foreach (char ch in digits)
            {
                int digit = ch <= '9' ? ch - '0' : (char.ToLowerInvariant(ch) - 'a' + 10);
                value = value * 16 + digit;
            }

            return value;
        }

        if (!Regex.IsMatch(s, "^[+-]?(?:[0-9]+\\.?[0-9]*|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?$"))
        {
            return double.NaN;
        }

        if (double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out double parsed))
        {
            return parsed;
        }

        return double.NaN;
    }

    public static bool IsInteger(double value)
    {
        return !double.IsNaN(value) && !double.IsInfinity(value) && Math.Truncate(value) == value;
    }

    public static long RequireLong(double value)
    {
        return (long)value;
    }

    public static string FormatLong(long value)
    {
        return value.ToString(CultureInfo.InvariantCulture);
    }

    public static string JsNumberToString(double value)
    {
        if (double.IsNaN(value))
        {
            return "NaN";
        }

        if (double.IsInfinity(value))
        {
            return value > 0 ? "Infinity" : "-Infinity";
        }

        if (IsInteger(value))
        {
            return ((long)value).ToString(CultureInfo.InvariantCulture);
        }

        return value.ToString("R", CultureInfo.InvariantCulture);
    }

    public static long ParseIntHex(string text)
    {
        string s = text.TrimStart();
        int index = 0;
        bool negative = false;
        if (index < s.Length && (s[index] == '+' || s[index] == '-'))
        {
            negative = s[index] == '-';
            index += 1;
        }

        if (index + 1 < s.Length && s[index] == '0' && (s[index + 1] == 'x' || s[index + 1] == 'X'))
        {
            index += 2;
        }

        long value = 0;
        int digits = 0;
        while (index < s.Length)
        {
            char ch = s[index];
            int digit;
            if (ch >= '0' && ch <= '9')
            {
                digit = ch - '0';
            }
            else if (ch >= 'a' && ch <= 'f')
            {
                digit = ch - 'a' + 10;
            }
            else if (ch >= 'A' && ch <= 'F')
            {
                digit = ch - 'A' + 10;
            }
            else
            {
                break;
            }

            value = value * 16 + digit;
            digits += 1;
            index += 1;
        }

        if (digits == 0)
        {
            return long.MinValue;
        }

        return negative ? -value : value;
    }

    public static string HexLower(long value)
    {
        return "0x" + value.ToString("x", CultureInfo.InvariantCulture);
    }

    public static string HexLiteral(long value)
    {
        return HexLower(value) + "u";
    }

    public static string Pascal(string text)
    {
        return string.Concat(text.Split('_', StringSplitOptions.RemoveEmptyEntries)
            .Select(part => char.ToUpperInvariant(part[0]) + part.Substring(1)));
    }

    public static string QuoteC(string text)
    {
        return "\"" + text.Replace("\\", "\\\\").Replace("\"", "\\\"").Replace("\n", "\\n") + "\"";
    }

    public static string JsonQuote(string text)
    {
        var builder = new StringBuilder();
        builder.Append('"');
        foreach (char ch in text)
        {
            switch (ch)
            {
                case '"': builder.Append("\\\""); break;
                case '\\': builder.Append("\\\\"); break;
                case '\b': builder.Append("\\b"); break;
                case '\f': builder.Append("\\f"); break;
                case '\n': builder.Append("\\n"); break;
                case '\r': builder.Append("\\r"); break;
                case '\t': builder.Append("\\t"); break;
                default:
                    if (ch < 0x20)
                    {
                        builder.Append("\\u").Append(((int)ch).ToString("x4", CultureInfo.InvariantCulture));
                    }
                    else
                    {
                        builder.Append(ch);
                    }

                    break;
            }
        }

        builder.Append('"');
        return builder.ToString();
    }

    public static int CompareOrdinal(string left, string right)
    {
        return string.CompareOrdinal(left, right);
    }

    public static List<KeyValuePair<string, T>> SortedPairs<T>(IEnumerable<KeyValuePair<string, T>> pairs)
    {
        return pairs.OrderBy(pair => pair.Key, StringComparer.Ordinal).ToList();
    }
}
