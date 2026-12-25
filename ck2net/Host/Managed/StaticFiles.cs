using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>Path decoding and file metadata helpers shared by the static UI and asset routes.</summary>
    internal static class StaticFiles
    {
        private const int MaxSegmentLength = 255;

        private static readonly HashSet<string> ReservedNames = new(StringComparer.OrdinalIgnoreCase)
        {
            "CON", "PRN", "AUX", "NUL",
            "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
            "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
        };

        private static readonly UTF8Encoding StrictUtf8 = new(false, true);

        // Decode the raw request target directly so encoded separators and traversal are refused
        // instead of normalised by the server or the filesystem.
        internal static bool TryReadSegments(HttpRequest request, out List<string> segments)
        {
            segments = new List<string>();
            string raw = request.RawTarget;
            int query = raw.IndexOf('?');
            if (query >= 0)
                raw = raw.Substring(0, query);
            if (raw.Length == 0 || raw[0] != '/')
                return false;

            string[] rawSegments = raw.Split('/');
            for (int index = 1; index < rawSegments.Length; index++)
            {
                string rawSegment = rawSegments[index];
                if (rawSegment.Length == 0)
                    continue;
                if (!TryDecodeSegment(rawSegment, out string value))
                    return false;
                if (value == ".")
                    continue;
                if (value == ".." || value.Length > MaxSegmentLength || !IsValidSegment(value))
                    return false;
                segments.Add(value);
            }
            return true;
        }

        internal static bool TryAttributes(string path, out System.IO.FileAttributes attributes)
        {
            try
            {
                attributes = System.IO.File.GetAttributes(path);
                return true;
            }
            catch (Exception)
            {
                attributes = default;
                return false;
            }
        }

        internal static string BuildEtag(string identity, long length, DateTime modifiedUtc)
        {
            ulong hash = 14695981039346656037UL;
            foreach (byte value in Encoding.UTF8.GetBytes(identity))
            {
                hash ^= value;
                hash *= 1099511628211UL;
            }
            return "\"" + length.ToString(CultureInfo.InvariantCulture) + "-" +
                modifiedUtc.Ticks.ToString(CultureInfo.InvariantCulture) + "-" +
                hash.ToString("x16", CultureInfo.InvariantCulture) + "\"";
        }

        internal static bool MatchesIfNoneMatch(string? header, string etag)
        {
            if (string.IsNullOrEmpty(header))
                return false;
            foreach (string part in header.Split(','))
            {
                string tag = part.Trim();
                if (tag == "*")
                    return true;
                if (tag.StartsWith("W/", StringComparison.OrdinalIgnoreCase))
                    tag = tag.Substring(2).Trim();
                if (string.Equals(tag, etag, StringComparison.Ordinal))
                    return true;
            }
            return false;
        }

        private static bool TryDecodeSegment(string raw, out string value)
        {
            value = string.Empty;
            var bytes = new List<byte>(raw.Length);
            for (int index = 0; index < raw.Length; index++)
            {
                char character = raw[index];
                if (character == '%')
                {
                    if (index + 2 >= raw.Length)
                        return false;
                    int high = HexValue(raw[index + 1]);
                    int low = HexValue(raw[index + 2]);
                    if (high < 0 || low < 0)
                        return false;
                    byte decoded = (byte)((high << 4) | low);
                    if (decoded == (byte)'/' || decoded == (byte)'\\' || decoded < 0x20 ||
                        decoded == 0x7f)
                        return false;
                    bytes.Add(decoded);
                    index += 2;
                    continue;
                }
                if (character == '\\' || character < 0x20 || character > 0x7e)
                    return false;
                bytes.Add((byte)character);
            }
            try
            {
                value = StrictUtf8.GetString(bytes.ToArray());
            }
            catch (DecoderFallbackException)
            {
                return false;
            }
            return value.Length > 0;
        }

        private static int HexValue(char character)
        {
            if (character >= '0' && character <= '9')
                return character - '0';
            if (character >= 'a' && character <= 'f')
                return character - 'a' + 10;
            if (character >= 'A' && character <= 'F')
                return character - 'A' + 10;
            return -1;
        }

        private static bool IsValidSegment(string segment)
        {
            char last = segment[segment.Length - 1];
            if (last == '.' || last == ' ')
                return false;
            foreach (char character in segment)
            {
                if (character < 0x20 || character == 0x7f)
                    return false;
                if (character == ':' || character == '*' || character == '?' || character == '"' ||
                    character == '<' || character == '>' || character == '|')
                    return false;
            }
            string stem = segment;
            int dot = stem.IndexOf('.');
            if (dot >= 0)
                stem = stem.Substring(0, dot);
            return !ReservedNames.Contains(stem);
        }
    }
}
