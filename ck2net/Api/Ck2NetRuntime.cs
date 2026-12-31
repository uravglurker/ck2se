using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    /// <summary>The one seam between this assembly and the native host.</summary>
    internal static unsafe partial class Ck2NetRuntime
    {
        // Reported as Ck2NetHost_SizeOfTable; the host allocates this many bytes.
        internal static readonly int SizeOfTable = sizeof(Table);

        /// <summary>The create_character creator's argument block. Mirrors ck2net::CreateCharacterSpec
        /// (ck2net_character.h): 104 bytes on x64, the dynasty at +64. Ints and pointers only, so it
        /// crosses the ABI the same way EventOptionSpec does.</summary>
        [StructLayout(LayoutKind.Sequential)]
        internal struct CreateCharacterSpecNative
        {
            public int Age;
            public int Female;
            public int RandomTraits;
            public int HasAttributes;
            public int Diplomacy;
            public int Martial;
            public int Stewardship;
            public int Intrigue;
            public int Learning;
            public int TraitCount;
            public nint Name;
            public nint Culture;
            public nint Religion;
            public long Dynasty;
            public nint Dna;
            public nint Traits;
            public nint Father;
            public nint Mother;
        }

        // Level passed to Table.Log. 0 = info, 1 = warning, 2 = error.
        internal const int LogLevelInfo = 0;
        internal const int LogLevelWarning = 1;
        internal const int LogLevelError = 2;

        internal const int BindOk = 0;
        internal const int BindNullTable = 1;
        internal const int BindVersionMismatch = 2;
        internal const int BindAlreadyBound = 3;
        internal const int BindFailed = 4;

        internal enum ValueKind
        {
            None = 0,
            Int = 1,
            Bool = 2,
            String = 3,
            Scope = 4,
        }

        /// <summary>One defined_text entry. Mirrors ck2net::content::DefinedTextEntrySpec: the key
        /// at +0, the trigger body and state, then the weight factor. Pointer-sized, 32 bytes.</summary>
        [StructLayout(LayoutKind.Sequential)]
        internal struct DefinedTextEntrySpecNative
        {
            public nint LocalisationKey;
            public nint TriggerBody;
            public nint TriggerState;
            public int Weight;
            public int Reserved;
        }

        /// <summary>One defined_text entry with its text form. Mirrors
        /// ck2net::DefinedTextEntrySpecV2: the static text at +0 (null for a callback), the trigger
        /// body and state, the weight factor, then the text callback body and state. 48 bytes.</summary>
        [StructLayout(LayoutKind.Sequential)]
        internal struct DefinedTextEntrySpecV2Native
        {
            public nint Text;
            public nint TriggerBody;
            public nint TriggerState;
            public int Weight;
            public int Reserved;
            public nint TextBody;
            public nint TextState;
        }

        /// <summary>One targeted decision's section and target slots. The ints come first so the
        /// pointer block starts at +40 with no padding either side can disagree on.</summary>
        [StructLayout(LayoutKind.Sequential)]
        internal struct DecisionScopeSpecNative
        {
            public int SectionToken;
            public int ThirdPartyFrom;
            public int ShowThirdPartyScore;
            public int ShowThirdPartyPotential;
            public int ThirdPartyScoreFactor;
            public int AcceptanceFactor;
            public int AcceptanceThreshold;
            public int AcceptanceShowMaybe;
            public int ThirdPartyScoreSpecCount;
            public int AcceptanceSpecCount;
            public nint Filter;
            public nint AiTargetFilter;
            public nint ThirdPartyFilter;
            public nint AiThirdPartyFilter;
            public nint FromPotentialBody;
            public nint FromPotentialState;
            public nint ThirdPartyPotentialBody;
            public nint ThirdPartyPotentialState;
            public nint ThirdPartyAllowBody;
            public nint ThirdPartyAllowState;
            public nint ThirdPartyScoreBody;
            public nint ThirdPartyScoreState;
            public nint ThirdPartyScoreSpecs;
            public nint AcceptanceBody;
            public nint AcceptanceState;
            public nint AcceptanceSpecs;
        }

        private static Table _table;
        private static volatile bool _bound;
        private static Ck2NetRegistry? _registry;

        private static readonly object BindGate = new();

        // The configuring thread's mod id; any other thread sees empty and is refused registration.
        [ThreadStatic] private static string? _modId;

        // The configuring mod's root; left set after EndMod so ModPath answers the last configured
        // mod's root, and cleared when that mod's Configure is rejected.
        private static string? _modPath;
        private static readonly Dictionary<string, (string ModId, Decision Definition)> Decisions =
            new(StringComparer.Ordinal);

        private static readonly Dictionary<nint, BodyOwner> Bodies = new();

        private sealed class BodyOwner
        {
            internal BodyOwner(string modId, string kind, string key, string? slot = null)
            {
                ModId = modId;
                Kind = kind;
                Key = key;
                Slot = slot;
            }

            internal string ModId { get; }

            internal string Kind { get; }

            internal string Key { get; }

            internal string? Slot { get; }
        }

        /// <summary>The single registry the host passes to each mod's Configure.</summary>
        internal static Ck2NetRegistry Registry =>
            _registry ?? throw new InvalidOperationException("Ck2Net host is not attached");

        internal static int Bind(nint table)
        {
            if (table == 0)
                return BindNullTable;

            lock (BindGate)
            {
                if (_bound)
                    return BindAlreadyBound;

                int code = ReadTable(table, out Table source);
                if (code != BindOk)
                    return code;

                _table = source;
                _registry = new Ck2NetRegistry();
                _bound = true;
                return BindOk;
            }
        }

        /// <summary>Bind another table over the one this process holds, for a run that hosts two tables in one process: the offline image host beside the scope harness.</summary>
        internal static int Rebind(nint table)
        {
            lock (BindGate)
            {
                int code = ReadTable(table, out Table source);
                if (code != BindOk)
                    return code;

                _table = source;
                _bound = true;
                return BindOk;
            }
        }

        /// <summary>The null and version checks both entry points make, and the struct read they share.</summary>
        private static int ReadTable(nint table, out Table source)
        {
            source = default;
            if (table == 0)
                return BindNullTable;
            if (*(int*)table != Version)
                return BindVersionMismatch;

            source = *(Table*)table;
            return BindOk;
        }

        internal static bool IsBound => _bound;

        /// <summary>The bound table.</summary>
        internal static Table Host
        {
            get
            {
                if (!_bound)
                    throw new InvalidOperationException("Ck2Net host is not attached");
                return _table;
            }
        }
    }
}
