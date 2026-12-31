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
        internal const int WorldSourceCharacters = 0;
        internal const int WorldSourceProvinces = 1;
        internal const int WorldSourceTitles = 2;

        /// <summary>The enumerated id count of one world source.</summary>
        internal static unsafe int WorldSourceCount(int source)
        {
            if (!_bound)
                return 0;
            string caller = CurrentCaller;
            fixed (byte* callerUtf8 = Utf8Z(caller))
                return Host.WorldSourceCount(source, caller.Length == 0 ? (nint)0 : (nint)callerUtf8);
        }

        /// <summary>The enumerated id count without recording a scan.</summary>
        internal static unsafe int WorldSourceSize(int source)
        {
            if (!_bound)
                return 0;
            return Host.WorldSourceStep(source, -1, null);
        }

        /// <summary>The enumerated count and, when the index is in range, the id at it.</summary>
        internal static unsafe int WorldSourceStep(int source, int index, out int id)
        {
            id = -1;
            if (!_bound)
                return 0;
            int resolved = -1;
            int count = Host.WorldSourceStep(source, index, &resolved);
            if (index >= 0 && index < count)
                id = resolved;
            return count;
        }

        /// <summary>`scaled_wealth = X` as an effect: the treasury moves by X of the character's
        /// yearly income, floored at one gold in either direction (0x14055FC20#L58-L93). The
        /// operand is script thousandths; the engine's own add takes the Q15 delta
        /// (0x14024BAA0), the negative side its remove (0x14024BF80).</summary>
        internal static unsafe bool ScaledWealth(nint character, double amount)
        {
            if (!_bound || character == 0)
                return false;
            return Host.ScaledWealth(character, ScriptUnits.ToMilliUnits(amount)) != 0;
        }

        /// <summary>`scaled_wealth = X` as a trigger: true when the treasury holds X of the
        /// character's yearly income (record+0x1F4 in Q15), the clause's own comparison. The
        /// operand is script thousandths; the body compares in Q15 (0x140B13510#L18-L35) and the
        /// clamp is the clause's own +0x90/+0x94, INT_MIN/INT_MAX for a bare key (0x140AC4190#L15-L16).</summary>
        internal static unsafe bool ScaledWealthIs(nint character, double years)
        {
            if (!_bound || character == 0)
                return false;
            return Host.ScaledWealthIs(character, ScriptUnits.ToMilliUnits(years)) != 0;
        }

        /// <summary>`has_global_flag`: probes the world's flag store at world+0x68 without inserting; false for null or empty, unbound or an unresolved world.</summary>
        internal static unsafe byte HasGlobalFlag(string? name)
        {
            if (!_bound || string.IsNullOrEmpty(name))
                return 0;
            fixed (byte* utf8 = Utf8Z(name))
                return Host.HasGlobalFlag((nint)utf8);
        }

        /// <summary>`set_global_flag`: interns the bare name and stamps or refreshes its date in the world's flag store at world+0x68.</summary>
        internal static unsafe void SetGlobalFlag(string? name)
        {
            if (!_bound || string.IsNullOrEmpty(name))
                return;
            fixed (byte* utf8 = Utf8Z(name))
                Host.SetGlobalFlag((nint)utf8);
        }

        /// <summary>`clr_global_flag`: probes the intern table only and removes the bare name and its date from the world's flag store at world+0x68.</summary>
        internal static unsafe void ClearGlobalFlag(string? name)
        {
            if (!_bound || string.IsNullOrEmpty(name))
                return;
            fixed (byte* utf8 = Utf8Z(name))
                Host.ClearGlobalFlag((nint)utf8);
        }

        /// <summary>A province id -&gt; its handle.</summary>
        internal static Province ProvinceFromId(int id) =>
            id <= 0 ? default : new Province(new Scope((nint)id, ScopeKind.Province, id));

        /// <summary>A province's level in one technology, by the technology's script name: the
        /// engine's CTechLevelTrigger reads the province's +0x110 array at the technology's table
        /// index (0x140B06930#L54-L58, the /1000 at #L78). -1 for an empty province id or an
        /// unknown technology.</summary>
        internal static unsafe int ProvinceTechLevel(int id, string name)
        {
            if (!_bound || id <= 0 || string.IsNullOrEmpty(name))
                return -1;
            fixed (byte* utf8 = Utf8Z(name))
                return Host.ProvinceTechLevel(id, (nint)utf8);
        }
    }
}
