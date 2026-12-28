using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>Per-mod keybind surfaces; state and events are global through the shared backend.</summary>
    internal static class KeybindRuntime
    {
        private static readonly object Gate = new();
        private static readonly Dictionary<string, KeybindApi> Apis = new(StringComparer.Ordinal);

        internal static KeybindApi ForCurrentMod()
        {
            string modId = Ck2NetRuntime.CurrentModId;
            return GetOrCreate(modId);
        }

        internal static KeybindApi GetOrCreate(string modId)
        {
            lock (Gate)
            {
                if (!Apis.TryGetValue(modId, out KeybindApi? api))
                {
                    api = new KeybindApi(modId);
                    Apis[modId] = api;
                }
                return api;
            }
        }

        internal static KeybindApi[] Snapshot()
        {
            lock (Gate)
            {
                var result = new KeybindApi[Apis.Count];
                Apis.Values.CopyTo(result, 0);
                return result;
            }
        }

        internal static void Reset()
        {
            lock (Gate)
                Apis.Clear();
        }
    }
}
