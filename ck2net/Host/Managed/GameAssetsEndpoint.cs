using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET/HEAD /game/assets/&lt;root&gt;/...: serves active-mod then game-install assets read-only.</summary>
    internal static class GameAssetsEndpoint
    {
        private const long ImageOrDataCap = 32L * 1024 * 1024;
        private const long AudioCap = 64L * 1024 * 1024;
        private const string CacheControl = "private, max-age=3600";

        private static readonly string[] DataRoots =
        {
            "localisation", "common", "history", "interface", "map",
        };

        private static readonly IReadOnlyDictionary<string, string> NoSniffHeaders =
            new Dictionary<string, string>(StringComparer.Ordinal)
            {
                ["X-Content-Type-Options"] = "nosniff",
            };

        private static readonly object LogGate = new();
        private static readonly HashSet<string> Logged = new(StringComparer.OrdinalIgnoreCase);

        private enum ResolutionStatus
        {
            NotFound,
            Refused,
            Found,
        }

        internal static HttpResult Handle(HttpRequest request)
        {
            if (!StaticFiles.TryReadSegments(request, out List<string> segments) ||
                segments.Count < 4 ||
                !string.Equals(segments[0], "game", StringComparison.OrdinalIgnoreCase) ||
                !string.Equals(segments[1], "assets", StringComparison.OrdinalIgnoreCase))
                return Deny("asset path is not allowed");

            string rootName = segments[2].ToLowerInvariant();
            if (!IsKnownRoot(rootName))
                return Deny("unknown asset root");
            List<string> path = segments.GetRange(3, segments.Count - 3);
            if (!TryContentType(rootName, Path.GetExtension(path[path.Count - 1]), out string? contentType))
                return Deny("asset type is not served");

            string? dataRoot = null;
            List<string> resolvePath;
            if (rootName == "data")
            {
                dataRoot = CanonicalDataRoot(path[0]);
                if (dataRoot == null || path.Count < 2)
                    return Deny("asset path is not allowed");
                resolvePath = path.GetRange(1, path.Count - 1);
            }
            else
            {
                resolvePath = path;
            }

            ResolutionStatus resolution = Resolve(rootName, dataRoot, resolvePath, out string owner,
                out string fullPath);
            if (resolution == ResolutionStatus.Refused)
                return Deny("asset path is not allowed");
            if (resolution == ResolutionStatus.NotFound)
                return Deny("no such asset");

            bool audio = rootName == "sound" || rootName == "music";
            long cap = audio ? AudioCap : ImageOrDataCap;
            bool isHead = string.Equals(request.Method, "HEAD", StringComparison.OrdinalIgnoreCase);
            string relativeIdentity = rootName + "/" + string.Join("/", path);
            try
            {
                using var stream = new FileStream(fullPath, FileMode.Open, FileAccess.Read, FileShare.Read);
                long length = stream.Length;
                if (length > cap)
                {
                    LogOnce(owner + "|" + relativeIdentity,
                        $"ck2net: asset '{relativeIdentity}' is too large ({length} bytes, limit {cap}) - answered 404");
                    return Deny("asset exceeds the size limit");
                }
                DateTime modifiedUtc = File.GetLastWriteTimeUtc(fullPath);
                string etag = StaticFiles.BuildEtag(owner + "|" + relativeIdentity, length, modifiedUtc);
                var headers = new Dictionary<string, string>(StringComparer.Ordinal)
                {
                    ["ETag"] = etag,
                    ["Cache-Control"] = CacheControl,
                    ["X-Content-Type-Options"] = "nosniff",
                };
                if (audio)
                    headers["Accept-Ranges"] = "bytes";
                if (StaticFiles.MatchesIfNoneMatch(request.HeaderValue("If-None-Match"), etag))
                    return HttpResult.NotModified(headers);

                if (audio)
                    return ServeAudio(request, isHead, stream, length, contentType!, headers);
                if (isHead)
                    return HttpResult.HeadBinary(200, length, contentType!, headers);
                return HttpResult.Bytes(ReadAll(stream, length), contentType!, headers);
            }
            catch (FileNotFoundException)
            {
                return Deny("no such asset");
            }
            catch (DirectoryNotFoundException)
            {
                return Deny("no such asset");
            }
            catch (IOException)
            {
                return Deny("no such asset");
            }
            catch (UnauthorizedAccessException)
            {
                return Deny("no such asset");
            }
        }

        private static HttpResult ServeAudio(HttpRequest request, bool isHead, FileStream stream,
            long length, string contentType, Dictionary<string, string> headers)
        {
            string? rangeHeader = request.HeaderValue("Range");
            if (string.IsNullOrEmpty(rangeHeader))
            {
                if (isHead)
                    return HttpResult.HeadBinary(200, length, contentType, headers);
                return HttpResult.Bytes(ReadAll(stream, length), contentType, headers);
            }
            if (!TryParseRange(rangeHeader, length, out long start, out long end))
            {
                var errorHeaders = new Dictionary<string, string>(headers, StringComparer.Ordinal)
                {
                    ["Content-Range"] = "bytes */" + length.ToString(CultureInfo.InvariantCulture),
                };
                return HttpResult.Error(416, "the requested byte range is not satisfiable")
                    .WithHeaders(errorHeaders);
            }

            long count = end - start + 1;
            headers["Content-Range"] = "bytes " + start.ToString(CultureInfo.InvariantCulture) +
                "-" + end.ToString(CultureInfo.InvariantCulture) + "/" +
                length.ToString(CultureInfo.InvariantCulture);
            if (isHead)
                return HttpResult.HeadBinary(206, count, contentType, headers);
            var slice = new byte[(int)count];
            stream.Seek(start, SeekOrigin.Begin);
            if (count > 0)
                stream.ReadExactly(slice);
            return HttpResult.Binary(206, slice, contentType, headers);
        }

        private static byte[] ReadAll(FileStream stream, long length)
        {
            var buffer = new byte[(int)length];
            if (length > 0)
                stream.ReadExactly(buffer);
            return buffer;
        }

        private static bool TryParseRange(string header, long length, out long start, out long end)
        {
            start = 0;
            end = 0;
            string text = header.Trim();
            const string prefix = "bytes=";
            if (!text.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
                return false;
            text = text.Substring(prefix.Length).Trim();
            if (text.Length == 0 || text.IndexOf(',') >= 0)
                return false;
            int dash = text.IndexOf('-');
            if (dash < 0)
                return false;
            string left = text.Substring(0, dash).Trim();
            string right = text.Substring(dash + 1).Trim();
            if (left.Length == 0)
            {
                if (!long.TryParse(right, NumberStyles.None, CultureInfo.InvariantCulture,
                        out long suffix) || suffix <= 0 || length <= 0)
                    return false;
                start = length - Math.Min(suffix, length);
                end = length - 1;
                return true;
            }
            if (!long.TryParse(left, NumberStyles.None, CultureInfo.InvariantCulture, out long first) ||
                first < 0 || first >= length)
                return false;
            if (right.Length == 0)
            {
                start = first;
                end = length - 1;
                return true;
            }
            if (!long.TryParse(right, NumberStyles.None, CultureInfo.InvariantCulture, out long last) ||
                last < first)
                return false;
            start = first;
            end = Math.Min(last, length - 1);
            return true;
        }

        private static ResolutionStatus Resolve(string rootName, string? dataRoot,
            List<string> resolvePath, out string owner, out string fullPath)
        {
            owner = string.Empty;
            fullPath = string.Empty;
            ModLoader.HostMod[] mods = ModLoader.ActiveMods();
            for (int index = mods.Length - 1; index >= 0; index--)
            {
                ResolutionStatus status = TryOwner(mods[index].Root, rootName, dataRoot, resolvePath,
                    out fullPath);
                if (status != ResolutionStatus.NotFound)
                {
                    if (status == ResolutionStatus.Found)
                        owner = "mod:" + mods[index].Id;
                    return status;
                }
            }

            string gameRoot = GameInstallRoot();
            if (gameRoot.Length > 0)
            {
                ResolutionStatus status = TryOwner(gameRoot, rootName, dataRoot, resolvePath, out fullPath);
                if (status == ResolutionStatus.Found)
                    owner = "game";
                return status;
            }
            return ResolutionStatus.NotFound;
        }

        private static ResolutionStatus TryOwner(string ownerRoot, string rootName, string? dataRoot,
            List<string> resolvePath, out string fullPath)
        {
            fullPath = string.Empty;
            if (rootName == "fonts")
            {
                ResolutionStatus fonts = TryCandidate(ownerRoot, new[] { "fonts" }, resolvePath,
                    out fullPath);
                if (fonts != ResolutionStatus.NotFound)
                    return fonts;
                return TryCandidate(ownerRoot, new[] { "gfx", "fonts" }, resolvePath, out fullPath);
            }
            if (rootName == "data")
                return TryCandidate(ownerRoot, new[] { dataRoot! }, resolvePath, out fullPath);
            return TryCandidate(ownerRoot, new[] { rootName }, resolvePath, out fullPath);
        }

        // Every base component below ownerRoot is checked for reparse points: a junction at
        // <owner>\gfx must not let <owner>\gfx\fonts escape the asset root.
        private static ResolutionStatus TryCandidate(string ownerRoot, string[] baseSegments,
            List<string> segments, out string fullPath)
        {
            fullPath = string.Empty;
            string current = ownerRoot;
            foreach (string segment in baseSegments)
            {
                current = Path.Combine(current, segment);
                if (!StaticFiles.TryAttributes(current, out FileAttributes baseAttributes))
                    return ResolutionStatus.NotFound;
                if ((baseAttributes & FileAttributes.ReparsePoint) != 0)
                    return ResolutionStatus.Refused;
                if ((baseAttributes & FileAttributes.Directory) == 0)
                    return ResolutionStatus.NotFound;
            }

            for (int index = 0; index < segments.Count; index++)
            {
                current = Path.Combine(current, segments[index]);
                if (!StaticFiles.TryAttributes(current, out FileAttributes attributes))
                    return ResolutionStatus.NotFound;
                if ((attributes & FileAttributes.ReparsePoint) != 0)
                    return ResolutionStatus.Refused;
                bool isDirectory = (attributes & FileAttributes.Directory) != 0;
                if (index < segments.Count - 1)
                {
                    if (!isDirectory)
                        return ResolutionStatus.NotFound;
                    continue;
                }
                if (isDirectory)
                    return ResolutionStatus.NotFound;
            }
            fullPath = current;
            return ResolutionStatus.Found;
        }

        internal static string GameInstallRoot()
        {
            string? configured = Environment.GetEnvironmentVariable("CK2NET_GAME_DIR");
            if (!string.IsNullOrWhiteSpace(configured))
            {
                try
                {
                    return Path.GetFullPath(configured.Trim());
                }
                catch (Exception)
                {
                }
            }
            return GameScreenshotEndpoint.GameInstallDirectory();
        }

        private static bool IsKnownRoot(string rootName) =>
            rootName == "gfx" || rootName == "sound" || rootName == "music" ||
            rootName == "fonts" || rootName == "data";

        private static string? CanonicalDataRoot(string segment)
        {
            foreach (string root in DataRoots)
            {
                if (string.Equals(segment, root, StringComparison.OrdinalIgnoreCase))
                    return root;
            }
            return null;
        }

        private static bool TryContentType(string rootName, string extension, out string? contentType)
        {
            contentType = null;
            string ext = extension.ToLowerInvariant();
            switch (rootName)
            {
                case "gfx":
                    switch (ext)
                    {
                        case ".png": contentType = "image/png"; return true;
                        case ".jpg":
                        case ".jpeg": contentType = "image/jpeg"; return true;
                        case ".webp": contentType = "image/webp"; return true;
                        case ".gif": contentType = "image/gif"; return true;
                        default: return false;
                    }
                case "sound":
                case "music":
                    switch (ext)
                    {
                        case ".wav": contentType = "audio/wav"; return true;
                        case ".ogg": contentType = "audio/ogg"; return true;
                        case ".mp3": contentType = "audio/mpeg"; return true;
                        default: return false;
                    }
                case "fonts":
                    switch (ext)
                    {
                        case ".ttf": contentType = "font/ttf"; return true;
                        case ".otf": contentType = "font/otf"; return true;
                        case ".woff": contentType = "font/woff"; return true;
                        case ".woff2": contentType = "font/woff2"; return true;
                        default: return false;
                    }
                case "data":
                    switch (ext)
                    {
                        case ".txt": contentType = "text/plain"; return true;
                        case ".csv": contentType = "text/csv"; return true;
                        case ".json": contentType = "application/json"; return true;
                        case ".yml":
                        case ".gui": contentType = "application/octet-stream"; return true;
                        default: return false;
                    }
                default:
                    return false;
            }
        }

        private static HttpResult Deny(string message) =>
            HttpResult.NotFound(message).WithHeaders(NoSniffHeaders);

        private static void LogOnce(string key, string message)
        {
            lock (LogGate)
            {
                if (!Logged.Add(key))
                    return;
            }
            ModLoader.Log(1, message);
        }
    }
}
