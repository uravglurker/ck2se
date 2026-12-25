using System;
using System.Collections.Generic;
using System.IO;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET/HEAD /ui/&lt;mod&gt;/...: serves an active mod's &lt;mod&gt;\ui files read-only.</summary>
    internal static class UiStaticEndpoint
    {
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

        internal static HttpResult Handle(HttpRequest request)
        {
            string mod = request.RouteValue("mod") ?? string.Empty;
            if (!ModLoader.TryGetUiRoot(mod, out string uiRoot))
                return HttpResult.NotFound($"no active mod named '{mod}'");
            if (!StaticFiles.TryReadSegments(request, out List<string> decoded) ||
                decoded.Count < 2 ||
                !string.Equals(decoded[0], "ui", StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(decoded[1], mod, StringComparison.Ordinal))
                return HttpResult.NotFound("mod UI path is not allowed");
            List<string> segments = decoded.GetRange(2, decoded.Count - 2);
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

            string etag = StaticFiles.BuildEtag(relative, content.Length, modifiedUtc);
            var headers = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                ["ETag"] = etag,
                ["Cache-Control"] = "no-cache",
                ["X-Content-Type-Options"] = "nosniff",
            };
            if (StaticFiles.MatchesIfNoneMatch(request.HeaderValue("If-None-Match"), etag))
                return HttpResult.NotModified(headers);

            return HttpResult.Bytes(content, ContentTypeFor(target), headers);
        }

        private static bool TryFindFile(string uiRoot, List<string> segments, out string target,
            out string relative)
        {
            target = string.Empty;
            relative = string.Empty;
            if (!StaticFiles.TryAttributes(uiRoot, out FileAttributes rootAttributes) ||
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
                if (!StaticFiles.TryAttributes(current, out FileAttributes attributes))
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
            if (!StaticFiles.TryAttributes(target, out FileAttributes attributes))
                return false;
            return (attributes & (FileAttributes.Directory | FileAttributes.ReparsePoint)) == 0;
        }

        private static string ContentTypeFor(string path)
        {
            string extension = Path.GetExtension(path);
            return ContentTypes.TryGetValue(extension, out string? contentType)
                ? contentType
                : "application/octet-stream";
        }
    }
}
