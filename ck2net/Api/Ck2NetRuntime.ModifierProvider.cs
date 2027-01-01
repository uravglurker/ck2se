using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        // The providers the host accepted at apply, in registration order.
        private static readonly List<(string ModId, string Id)> ModifierProviderList = new();

        /// <summary>The accepted modifier providers in registration order: the (mod id, provider id) pairs the host holds.</summary>
        internal static IReadOnlyList<(string ModId, string Id)> ModifierProviders => ModifierProviderList;

        /// <summary>Records one modifier provider for the apply pass; answers the id.</summary>
        internal static string QueueModifierProvider(string id, nint body, nint state)
        {
            if (!EnsureConfigure("modifier provider", id, state))
                return id;
            Pending.Add(new PendingModifierProvider(CurrentModId, id, body, state));
            return id;
        }

        /// <summary>True when this mod already registered a provider under id: the managed half of the duplicate refusal, which the host answers too.</summary>
        private static bool ModifierProviderTaken(string modId, string id)
        {
            foreach ((string ModId, string Id) pair in ModifierProviderList)
                if (string.Equals(pair.ModId, modId, StringComparison.Ordinal) &&
                    string.Equals(pair.Id, id, StringComparison.Ordinal))
                    return true;
            return false;
        }

        /// <summary>Registers CK2NET's one internal modifier provider for the custom- and dynamic-modifier stores, once for the process: the first Configure that declares a custom or a dynamic modifier registers it, and a rejected Configure that discarded its queue leaves it to the next one.</summary>
        internal static void QueueModifierSurfaceProvider()
        {
            if (ModifierSurfaceProviderQueued())
                return;
            Registry.ModifierProvider(ModifierSurface.ProviderId, ModifierSurface.Contribute);
        }

        /// <summary>True when the internal provider is already applied or queued by the Configure running now.</summary>
        private static bool ModifierSurfaceProviderQueued()
        {
            foreach ((string ModId, string Id) pair in ModifierProviderList)
                if (string.Equals(pair.Id, ModifierSurface.ProviderId, StringComparison.Ordinal))
                    return true;
            foreach (PendingOp op in Pending)
                if (op is PendingModifierProvider provider &&
                    string.Equals(provider.Id, ModifierSurface.ProviderId, StringComparison.Ordinal))
                    return true;
            return false;
        }

        private static readonly HashSet<nint> ProviderRefusalsReported = new();

        /// <summary>One line per provider state whose answer held an entry with no name or no block; the recalculation may call it every pass.</summary>
        private static void ReportModifierProviderRefusal(nint state)
        {
            bool first;
            lock (ProviderRefusalsReported)
                first = ProviderRefusalsReported.Add(state);
            if (!first)
                return;
            string text = Bodies.TryGetValue(state, out BodyOwner? owner)
                ? $"ck2net: mod '{owner.ModId}': {owner.Kind} '{owner.Key}' answered an entry with no name or no block - skipped"
                : "ck2net: a modifier provider answered an entry with no name or no block - skipped";
            LogLine(LogLevelWarning, text);
        }
    }
}
