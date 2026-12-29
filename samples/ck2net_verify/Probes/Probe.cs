using System;
using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    /// <summary>What a probe body runs against. Character is valid only for the enclosing
    /// game-thread call.</summary>
    internal sealed class ProbeContext
    {
        internal ProbeContext(Character character)
        {
            Character = character;
        }

        internal Character Character { get; }
    }

    /// <summary>A probe's verdict: pass or fail plus one short line of evidence.</summary>
    internal sealed class ProbeResult
    {
        private ProbeResult(bool pass, string detail)
        {
            Pass = pass;
            Detail = detail;
        }

        internal bool Pass { get; }

        internal string Detail { get; }

        internal static ProbeResult Ok(string detail) => new(true, detail);

        internal static ProbeResult Fail(string detail) => new(false, detail);
    }

    /// <summary>One probe: stable id (its area), title and a run returning pass/fail and detail.</summary>
    internal sealed class Probe
    {
        internal Probe(string id, string title, bool needsCharacter, Func<ProbeContext, ProbeResult> run)
        {
            if (string.IsNullOrWhiteSpace(id))
                throw new ArgumentException("a probe needs an id", nameof(id));
            if (string.IsNullOrWhiteSpace(title))
                throw new ArgumentException("a probe needs a title", nameof(title));
            Id = id;
            Title = title;
            NeedsCharacter = needsCharacter;
            Run = run ?? throw new ArgumentNullException(nameof(run));
        }

        internal string Id { get; }

        internal string Title { get; }

        internal bool NeedsCharacter { get; }

        internal Func<ProbeContext, ProbeResult> Run { get; }
    }
}
