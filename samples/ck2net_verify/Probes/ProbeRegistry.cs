using System;
using System.Collections.Generic;

namespace Ck2NetVerify.Probes
{
    /// <summary>The mod's probe list, in registration order. Later probes are appended in
    /// Configure through Register.</summary>
    internal sealed class ProbeRegistry
    {
        private readonly List<Probe> _probes = new();

        internal int Count => _probes.Count;

        internal IReadOnlyList<Probe> Probes => _probes;

        internal void Register(Probe probe)
        {
            ArgumentNullException.ThrowIfNull(probe);
            foreach (Probe existing in _probes)
            {
                if (string.Equals(existing.Id, probe.Id, StringComparison.Ordinal))
                    throw new InvalidOperationException("duplicate probe id '" + probe.Id + "'");
            }
            _probes.Add(probe);
        }
    }
}
