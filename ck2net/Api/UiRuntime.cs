using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>Per-mod UI objects and registration limits for the managed web UI model.</summary>
    internal static class UiRuntime
    {
        internal const int MaxViewsPerMod = 16;
        internal const int MaxViewsPerSession = 48;
        internal const int MaxRemoteOriginsPerMod = 8;
        internal const int MaxMessageBytes = 64 * 1024;
        internal const int MaxOutgoingQueue = 128;
        internal const int MaxMessageTypeLength = 64;
        internal const int MinViewSide = 32;
        internal const int MaxViewSide = 4096;

        private static readonly object Gate = new();
        private static readonly Dictionary<string, UiApi> Apis = new(StringComparer.Ordinal);
        private static int _registeredViews;
        private static long _createSeq;

        internal static UiApi ForCurrentMod()
        {
            string modId = Ck2NetRuntime.CurrentModId;
            return GetOrCreate(modId);
        }

        internal static UiApi GetOrCreate(string modId)
        {
            lock (Gate)
            {
                if (!Apis.TryGetValue(modId, out UiApi? api))
                {
                    api = new UiApi(modId);
                    Apis[modId] = api;
                }
                return api;
            }
        }

        internal static UiApi? Find(string modId)
        {
            lock (Gate)
                return Apis.TryGetValue(modId, out UiApi? api) ? api : null;
        }

        internal static UiApi[] Snapshot()
        {
            lock (Gate)
            {
                var result = new UiApi[Apis.Count];
                Apis.Values.CopyTo(result, 0);
                return result;
            }
        }

        internal static long NextCreateSeq()
        {
            lock (Gate)
                return ++_createSeq;
        }

        internal static bool TryReserveView()
        {
            lock (Gate)
            {
                if (_registeredViews >= MaxViewsPerSession)
                    return false;
                ++_registeredViews;
                return true;
            }
        }

        internal static void Reset()
        {
            lock (Gate)
            {
                Apis.Clear();
                _registeredViews = 0;
                _createSeq = 0;
            }
        }

        internal static bool IsValidViewId(string? id, out string reason)
        {
            if (string.IsNullOrEmpty(id))
            {
                reason = "the id is empty";
                return false;
            }
            if (id.Length > 48)
            {
                reason = "the id is longer than 48 characters";
                return false;
            }
            foreach (char ch in id)
            {
                bool lower = ch >= 'a' && ch <= 'z';
                bool digit = ch >= '0' && ch <= '9';
                if (!lower && !digit && ch != '_')
                {
                    reason = "the id may contain only lower-case a-z, 0-9 and _";
                    return false;
                }
            }
            reason = string.Empty;
            return true;
        }

        internal static bool IsValidSource(UiApi owner, string? source, out string reason)
        {
            if (string.IsNullOrEmpty(source))
            {
                reason = "the source is empty";
                return false;
            }
            string relative = source;
            if (source.Contains("://", StringComparison.Ordinal))
            {
                string origin = owner.Origin;
                string prefix = origin.Length == 0 ? string.Empty : origin + "/ui/" + owner.ModId + "/";
                if (prefix.Length == 0 || !source.StartsWith(prefix, StringComparison.Ordinal))
                {
                    reason = "the source is not under the mod's UI root";
                    return false;
                }
                relative = source.Substring(prefix.Length);
            }
            if (!IsSafeRelativePath(relative))
            {
                reason = "the source is not a relative path under the mod's UI root";
                return false;
            }
            reason = string.Empty;
            return true;
        }

        internal static string LocalSource(UiApi owner, string source)
        {
            if (string.IsNullOrEmpty(source) || !source.Contains("://", StringComparison.Ordinal))
                return source;
            string origin = owner.Origin;
            string prefix = origin.Length == 0
                ? string.Empty
                : origin + "/ui/" + owner.ModId + "/";
            if (prefix.Length == 0 || !source.StartsWith(prefix, StringComparison.Ordinal))
                return source;
            return source.Substring(prefix.Length);
        }

        private static bool IsSafeRelativePath(string path)
        {
            if (path.Length == 0)
                return false;
            if (path.StartsWith("/", StringComparison.Ordinal) ||
                path.StartsWith("\\", StringComparison.Ordinal))
                return false;
            if (ContainsBadPathChar(path))
                return false;
            string decoded;
            try
            {
                decoded = Uri.UnescapeDataString(path);
            }
            catch (UriFormatException)
            {
                return false;
            }
            if (decoded.Length == 0 || ContainsBadPathChar(decoded))
                return false;
            return SegmentsSafe(path) && SegmentsSafe(decoded);
        }

        private static bool ContainsBadPathChar(string path) =>
            path.IndexOfAny(new[] { '\\', ':', '?', '#', '\0', '\r', '\n' }) >= 0;

        private static bool SegmentsSafe(string path)
        {
            bool any = false;
            foreach (string segment in path.Split('/'))
            {
                if (segment.Length == 0 || segment == "..")
                    return false;
                if (segment == ".")
                    continue;
                any = true;
            }
            return any;
        }

        internal static bool IsValidRemoteOrigin(string? origin)
        {
            if (string.IsNullOrEmpty(origin))
                return false;
            if (origin.IndexOfAny(new[] { ' ', '\t', '\r', '\n', '?', '#', '*', '@' }) >= 0)
                return false;
            if (origin.EndsWith("/", StringComparison.Ordinal))
                return false;
            if (!origin.StartsWith("https://", StringComparison.OrdinalIgnoreCase))
                return false;
            if (origin.IndexOf('/', "https://".Length) >= 0)
                return false;
            if (!Uri.TryCreate(origin, UriKind.Absolute, out Uri? uri))
                return false;
            if (!string.Equals(uri.Scheme, "https", StringComparison.OrdinalIgnoreCase))
                return false;
            if (string.IsNullOrEmpty(uri.Host) || uri.HostNameType == UriHostNameType.Unknown)
                return false;
            if (uri.UserInfo.Length != 0 || uri.Query.Length != 0 || uri.Fragment.Length != 0)
                return false;
            if (uri.AbsolutePath != "/")
                return false;
            return uri.Port > 0 && uri.Port <= 65535;
        }
    }
}
