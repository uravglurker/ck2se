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
        internal static byte[] Utf8Z(string text)
        {
            var bytes = new byte[Encoding.UTF8.GetByteCount(text) + 1];
            Encoding.UTF8.GetBytes(text, 0, text.Length, bytes, 0);
            return bytes;
        }

        internal static string ReadUtf8(nint text) => Marshal.PtrToStringUTF8(text) ?? string.Empty;

        [ThreadStatic] private static string? _bodyMod;
        [ThreadStatic] private static string? _callerMod;

        internal static string CurrentCaller =>
            _bodyMod ?? _callerMod ?? CurrentModId;

        internal static string? EnterCallerMod(string? mod)
        {
            string? previous = _callerMod;
            _callerMod = mod;
            return previous;
        }

        internal static void ExitCallerMod(string? previous) => _callerMod = previous;

        internal static string? EnterBody(nint state)
        {
            string? previous = _bodyMod;
            _bodyMod = Bodies.TryGetValue(state, out BodyOwner? owner) ? owner.ModId : null;
            return previous;
        }

        internal static void ExitBody(string? previous) => _bodyMod = previous;

        private static void ReleaseState(nint state)
        {
            if (state == 0)
                return;
            try
            {
                GCHandle.FromIntPtr(state).Free();
            }
            catch
            {
                // A handle another path already released is not worth a second failure.
            }
        }

        // A registration lives for the process, so its delegate is never released.
        internal static nint Store(Delegate body) => GCHandle.ToIntPtr(GCHandle.Alloc(body, GCHandleType.Normal));

        private static T Load<T>(nint state) where T : Delegate =>
            (T)GCHandle.FromIntPtr(state).Target!;

        /// <summary>Reports a body failure through the host's Log entry, naming the mod, the hook kind, the script key, the slot inside a decision or event.</summary>
        private static void Report(Exception exception, nint state, nint character)
        {
            try
            {
                string detail =
                    $"{exception.GetType().FullName}: {exception.Message}{Environment.NewLine}{exception.StackTrace}";
                string text = Bodies.TryGetValue(state, out BodyOwner? owner)
                    ? owner.Slot == null
                        ? $"ck2net: mod '{owner.ModId}': {owner.Kind} '{owner.Key}' threw at character {ScopeId(character)}: {detail}"
                        : $"ck2net: mod '{owner.ModId}': {owner.Kind} '{owner.Key}' slot '{owner.Slot}' threw at character {ScopeId(character)}: {detail}"
                    : $"ck2net: body threw at character {ScopeId(character)}: {detail}";
                LogLine(LogLevelError, text);
            }
            catch
            {
                // Losing the failure line is the only acceptable outcome on this path.
            }
        }

        private static readonly HashSet<nint> ReportedOnceStates = new();

        /// <summary>A defined_text text callback renders every frame its text is drawn: one log line per callback state, not one per render.</summary>
        private static void ReportOnce(Exception exception, nint state, nint character)
        {
            bool first;
            lock (ReportedOnceStates)
                first = ReportedOnceStates.Add(state);
            if (first)
                Report(exception, state, character);
        }

        /// <summary>The scope id for a failure line; an empty handle or a detached table is 0.</summary>
        private static int ScopeId(nint character)
        {
            if (character == 0)
                return 0;
            try
            {
                return Host.GetId(character);
            }
            catch
            {
                return 0;
            }
        }

        /// <summary>A mod's own line through the bound table's Log entry (ABI 13) at info level, written as given: the mod owns whatever prefix it wants, and the Api adds none.</summary>
        internal static unsafe void WriteLog(string text) => LogLine(LogLevelInfo, text);

        internal static unsafe void WriteWarning(string text) => LogLine(LogLevelWarning, text);

        /// <summary>One line through the bound table's Log entry.</summary>
        private static unsafe void LogLine(int level, string text)
        {
            try
            {
                if (!_bound)
                    return;
                var log = _table.Log;
                if (log == null)
                    return;

                byte[] utf8 = Encoding.UTF8.GetBytes(text);
                fixed (byte* textUtf8 = utf8)
                    log(level, textUtf8, utf8.Length);
            }
            catch
            {
                // A failure while reporting must not escape the seam either.
            }
        }
    }
}
