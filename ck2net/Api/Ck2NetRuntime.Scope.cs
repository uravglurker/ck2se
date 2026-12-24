using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        private const int MaxKeyBytes = 511;

        private static readonly ulong[] ScopeReported = new ulong[16];
        private static int _scopeReportedCount;
        private static readonly object ReportGate = new();

        // One warning per distinct key across all threads; the rings are reached on error paths from any thread.
        private static bool FirstReport(ulong[] seen, ref int count, ulong hash)
        {
            lock (ReportGate)
            {
                for (int index = 0; index < count; ++index)
                {
                    if (seen[index] == hash)
                        return false;
                }
                if (count < seen.Length)
                    seen[count++] = hash;
                return true;
            }
        }

        /// <summary>One navigation key resolved in one scope, with the script's own case folding.</summary>
        internal static int ScopeLink(nint scope, string key, out nint target, out ScopeKind kind)
        {
            target = 0;
            kind = ScopeKind.None;
            if (key == null)
                return -1;

            int length = key.Length;
            if (length == 0 || length > MaxKeyBytes)
                return -1;

            Table host = Host;
            byte* keyUtf8 = stackalloc byte[length + 1];
            for (int index = 0; index < length; ++index)
            {
                char ch = key[index];
                if (ch > 0x7F)
                    return -1;  // a nav key is ASCII
                if (ch >= 'A' && ch <= 'Z')
                    ch = (char)(ch + 32);
                keyUtf8[index] = (byte)ch;
            }
            keyUtf8[length] = 0;

            nint objectPointer = 0;
            int kindNumber = 0;
            int answer = host.ScopeLink(scope, (nint)keyUtf8, (nint)(&objectPointer), (nint)(&kindNumber));
            if (answer == 1)
            {
                target = objectPointer;
                kind = (ScopeKind)kindNumber;
            }
            return answer;
        }

        /// <summary>The kind a handle type names.</summary>
        internal static ScopeKind KindOf<T>() where T : struct
        {
            if (typeof(T) == typeof(Character))
                return ScopeKind.Character;
            if (typeof(T) == typeof(Title))
                return ScopeKind.Title;
            if (typeof(T) == typeof(Province))
                return ScopeKind.Province;
            if (typeof(T) == typeof(BloodlineInstance))
                return ScopeKind.Bloodline;
            throw new ArgumentException(
                $"'{typeof(T).Name}' is not a scope handle; use Character, Title, Province or BloodlineInstance");
        }

        private static T ToHandle<T>(nint pointer, ScopeKind kind) where T : struct
        {
            if (Unsafe.SizeOf<T>() != Unsafe.SizeOf<Scope>())
            {
                throw new InvalidOperationException(
                    $"scope handle {typeof(T).Name} is {Unsafe.SizeOf<T>()} bytes; the ABI-shaped Scope is {Unsafe.SizeOf<Scope>()}");
            }

            var scope = new Scope(pointer, kind, HandleId(pointer, kind));
            return Unsafe.As<Scope, T>(ref scope);
        }

        /// <summary>The id a handle carries, read once while the call that produced it is live: a character's +0x14, a title's pool slot, a province's own id.</summary>
        private static int HandleId(nint pointer, ScopeKind kind) => kind switch
        {
            ScopeKind.Character => Host.GetId(pointer),
            ScopeKind.Title => Host.TitleId(pointer),
            ScopeKind.Province => (int)(long)pointer,
            _ => 0,
        };

        internal static T ScopeValue<T>(nint scope, string key) where T : struct
        {
            TryScopeValue(scope, key, out T value);
            return value;
        }

        internal static bool TryScopeValue<T>(nint scope, string key, out T value) where T : struct
        {
            value = default;
            ScopeKind expected = KindOf<T>();
            ArgumentNullException.ThrowIfNull(key);

            int answer = ScopeLink(scope, key, out nint target, out ScopeKind kind);
            if (answer == 1)
            {
                if (kind == expected)
                {
                    value = ToHandle<T>(target, kind);
                    return true;
                }
                ReportScope(key, mismatch: true, kind, expected);
                return false;
            }
            if (answer == -1)
                ReportScope(key, mismatch: false, ScopeKind.None, expected);
            return false;
        }

        internal static Scope ScopeErased(nint scope, string key)
        {
            ArgumentNullException.ThrowIfNull(key);
            int answer = ScopeLink(scope, key, out nint target, out ScopeKind kind);
            if (answer == 1)
                return new Scope(target, kind, HandleId(target, kind));
            if (answer == -1)
                ReportScope(key, mismatch: false, ScopeKind.None, ScopeKind.None);
            return default;
        }

        /// <summary>One warning line for a key that will not produce a handle, naming the folded key and the reason.</summary>
        private static void ReportScope(string key, bool mismatch, ScopeKind produced, ScopeKind expected)
        {
            if (!ShouldReportScope(key, mismatch, produced))
                return;

            string normalized = key.ToLowerInvariant();
            string text = mismatch
                ? $"ck2net: scope '{normalized}' resolved to a {KindName(produced)}, but the handle is a {KindName(expected)} - default value"
                : $"ck2net: scope '{normalized}' is not a navigation key in this build, or its kind is not settled - default value";
            LogLine(1, text);
        }

        private static bool ShouldReportScope(string key, bool mismatch, ScopeKind produced)
        {
            ulong hash = 1469598103934665603UL;
            hash = Mix(hash, mismatch ? 2UL : 1UL);
            hash = Mix(hash, (ulong)(int)produced);
            for (int index = 0; index < key.Length; ++index)
            {
                char ch = key[index];
                if (ch >= 'A' && ch <= 'Z')
                    ch = (char)(ch + 32);
                hash = Mix(hash, ch);
            }

            return FirstReport(ScopeReported, ref _scopeReportedCount, hash);
        }

        private static ulong Mix(ulong hash, ulong value)
        {
            hash ^= value;
            return hash * 1099511628211UL;
        }

        private static string KindName(ScopeKind kind) => kind switch
        {
            ScopeKind.Character => "character",
            ScopeKind.Title => "title",
            ScopeKind.Province => "province",
            ScopeKind.Bloodline => "bloodline",
            ScopeKind.Object => "object",
            _ => "unknown scope",
        };

        internal static Character FromPointer(nint pointer)
        {
            if (pointer == 0)
                return default;
            return new Character(new Scope(pointer, ScopeKind.Character, Host.GetId(pointer)));
        }

        /// <summary>A title handle from the record a container step or a link produced, carrying the pool id the record already holds (-1 when the pool does not own it).</summary>
        internal static Title FromTitlePointer(nint pointer) =>
            new Title(new Scope(pointer, ScopeKind.Title, TitleId(pointer)));
    }
}
