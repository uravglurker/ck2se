using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET/HEAD /ui/&lt;mod&gt;/...: serves an active mod's &lt;mod&gt;\ui files read-only.</summary>
    internal static class UiStaticEndpoint
    {
        private const int MaxSegmentLength = 255;

        private static readonly Dictionary<string, string> ContentTypes = new(StringComparer.OrdinalIgnoreCase)
        {
            [".html"] = "text/html; charset=utf-8",
            [".css"] = "text/css; charset=utf-8",
            [".js"] = "text/javascript; charset=utf-8",
            [".mjs"] = "text/javascript; charset=utf-8",
            [".json"] = "application/json; charset=utf-8",
            [".svg"] = "image/svg+xml",
            [".png"] = "image/png",
            [".jpg"] = "image/jpeg",
            [".jpeg"] = "image/jpeg",
            [".webp"] = "image/webp",
            [".gif"] = "image/gif",
            [".ico"] = "image/x-icon",
            [".woff"] = "font/woff",
            [".woff2"] = "font/woff2",
            [".ttf"] = "font/ttf",
            [".otf"] = "font/otf",
            [".map"] = "application/json; charset=utf-8",
            [".wasm"] = "application/wasm",
            [".txt"] = "text/plain; charset=utf-8",
            [".wav"] = "audio/wav",
            [".ogg"] = "audio/ogg",
            [".mp3"] = "audio/mpeg",
        };

        private static readonly HashSet<string> ReservedNames = new(StringComparer.OrdinalIgnoreCase)
        {
            "CON", "PRN", "AUX", "NUL",
            "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
            "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
        };

        private static readonly UTF8Encoding StrictUtf8 = new(false, true);

        internal static HttpResult Handle(HttpRequest request)
        {
            string mod = request.RouteValue("mod") ?? string.Empty;
            if (!ModLoader.TryGetUiRoot(mod, out string uiRoot))
                return HttpResult.NotFound($"no active mod named '{mod}'");
            if (!TryReadRelativeSegments(request, mod, out List<string> segments))
                return HttpResult.NotFound("mod UI path is not allowed");
            if (!TryFindFile(uiRoot, segments, out string target, out string relative))
                return HttpResult.NotFound($"no mod UI file at {request.Path}");

            byte[] content;
            DateTime modifiedUtc;
            try
            {
                var info = new FileInfo(target);
                modifiedUtc = info.LastWriteTimeUtc;
                content = File.ReadAllBytes(target);
            }
            catch (FileNotFoundException)
            {
                return HttpResult.NotFound($"no mod UI file at {request.Path}");
            }
            catch (DirectoryNotFoundException)
            {
                return HttpResult.NotFound($"no mod UI file at {request.Path}");
            }
            catch (Exception)
            {
                return HttpResult.Error("the mod UI file could not be read");
            }

            string etag = BuildEtag(relative, content.Length, modifiedUtc);
            var headers = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                ["ETag"] = etag,
                ["Cache-Control"] = "no-cache",
                ["X-Content-Type-Options"] = "nosniff",
            };
            if (MatchesIfNoneMatch(request.HeaderValue("If-None-Match"), etag))
                return HttpResult.NotModified(headers);

            return HttpResult.Bytes(content, ContentTypeFor(target), headers);
        }

        // Validate the encoded request target directly so encoded separators and traversal are
        // refused instead of normalised by the server or the filesystem.
        private static bool TryReadRelativeSegments(HttpRequest request, string mod,
            out List<string> segments)
        {
            segments = new List<string>();
            string raw = request.RawTarget;
            int query = raw.IndexOf('?');
            if (query >= 0)
                raw = raw.Substring(0, query);
            if (raw.Length == 0 || raw[0] != '/')
                return false;

            string[] rawSegments = raw.Split('/');
            var decoded = new List<string>();
            for (int index = 1; index < rawSegments.Length; index++)
            {
                string rawSegment = rawSegments[index];
                if (rawSegment.Length == 0)
                    continue;
                if (!TryDecodeSegment(rawSegment, out string value))
                    return false;
                decoded.Add(value);
            }

            if (decoded.Count < 2 ||
                !string.Equals(decoded[0], "ui", StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(decoded[1], mod, StringComparison.Ordinal))
                return false;

            for (int index = 2; index < decoded.Count; index++)
            {
                string segment = decoded[index];
                if (segment == ".")
                    continue;
                if (segment == ".." || segment.Length > MaxSegmentLength || !IsValidSegment(segment))
                    return false;
                segments.Add(segment);
            }
            return true;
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

        private static bool TryFindFile(string uiRoot, List<string> segments, out string target,
            out string relative)
        {
            target = string.Empty;
            relative = string.Empty;
            if (!TryAttributes(uiRoot, out FileAttributes rootAttributes) ||
                (rootAttributes & FileAttributes.Directory) == 0 ||
                (rootAttributes & FileAttributes.ReparsePoint) != 0)
                return false;

            string current = uiRoot;
            string relativePath = string.Empty;
            for (int index = 0; index < segments.Count; index++)
            {
                string segment = segments[index];
                current = Path.Combine(current, segment);
                relativePath = relativePath.Length == 0 ? segment : relativePath + "/" + segment;
                if (!TryAttributes(current, out FileAttributes attributes))
                    return false;
                if ((attributes & FileAttributes.ReparsePoint) != 0)
                    return false;
                bool isDirectory = (attributes & FileAttributes.Directory) != 0;
                if (index < segments.Count - 1)
                {
                    if (!isDirectory)
                        return false;
                    continue;
                }
                if (!isDirectory)
                    continue;
                if (!TryIndexFile(current, relativePath, out current, out relativePath))
                    return false;
            }

            if (segments.Count == 0 &&
                !TryIndexFile(current, relativePath, out current, out relativePath))
                return false;

            target = current;
            relative = relativePath;
            return true;
        }

        private static bool TryIndexFile(string directory, string relativeDirectory,
            out string target, out string relative)
        {
            target = Path.Combine(directory, "index.html");
            relative = relativeDirectory.Length == 0 ? "index.html" : relativeDirectory + "/index.html";
            if (!TryAttributes(target, out FileAttributes attributes))
                return false;
            return (attributes & (FileAttributes.Directory | FileAttributes.ReparsePoint)) == 0;
        }

        private static bool TryAttributes(string path, out FileAttributes attributes)
        {
            try
            {
                attributes = File.GetAttributes(path);
                return true;
            }
            catch (Exception)
            {
                attributes = default;
                return false;
            }
        }

        private static string ContentTypeFor(string path)
        {
            string extension = Path.GetExtension(path);
            return ContentTypes.TryGetValue(extension, out string? contentType)
                ? contentType
                : "application/octet-stream";
        }

        private static string BuildEtag(string relative, long length, DateTime modifiedUtc)
        {
            ulong hash = 14695981039346656037UL;
            foreach (byte value in Encoding.UTF8.GetBytes(relative))
            {
                hash ^= value;
                hash *= 1099511628211UL;
            }
            return "\"" + length.ToString(CultureInfo.InvariantCulture) + "-" +
                modifiedUtc.Ticks.ToString(CultureInfo.InvariantCulture) + "-" +
                hash.ToString("x16", CultureInfo.InvariantCulture) + "\"";
        }

        private static bool MatchesIfNoneMatch(string? header, string etag)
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
    }
}
