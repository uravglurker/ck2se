using System;
using System.Collections.Generic;
using System.Globalization;
using Ck2Net.Api;

namespace Ck2NetVerify.Probes
{
    internal sealed class RunRequest
    {
        public int? Character { get; set; }
    }

    internal sealed class ProbeListEntry
    {
        public string Id { get; set; } = string.Empty;

        public string Title { get; set; } = string.Empty;
    }

    internal sealed class ProbeReply
    {
        public string Id { get; set; } = string.Empty;

        public string Title { get; set; } = string.Empty;

        public bool Pass { get; set; }

        public string Detail { get; set; } = string.Empty;
    }

    internal sealed class RunOutcome
    {
        public string? Error { get; set; }

        public List<ProbeReply> Replies { get; } = new();
    }

    /// <summary>The mod's HTTP routes: GET /ck2net_verify/probes lists the registry and
    /// POST /ck2net_verify/run executes it on the game thread.</summary>
    internal static class ProbeRoutes
    {
        private const string Prefix = "/ck2net_verify";

        internal static void Register(ICk2Net net, ProbeRegistry registry)
        {
            net.HttpApi.MapGet(Prefix + "/probes", request =>
            {
                var entries = new List<ProbeListEntry>();
                foreach (Probe probe in registry.Probes)
                {
                    entries.Add(new ProbeListEntry { Id = probe.Id, Title = probe.Title });
                }
                return HttpResult.Ok(entries);
            });

            net.HttpApi.MapPostAsync(Prefix + "/run", async request =>
            {
                int requested;
                try
                {
                    requested = ReadCharacterId(request);
                }
                catch (FormatException exception)
                {
                    return HttpResult.BadRequest(exception.Message);
                }

                RunOutcome outcome = await request.OnGameThread(() =>
                    RunOnGameThread(registry, requested));
                if (outcome.Error != null)
                    return HttpResult.NotFound(outcome.Error);
                return HttpResult.Ok(outcome.Replies);
            });
        }

        private static int ReadCharacterId(HttpRequest request)
        {
            RunRequest? body = request.Body<RunRequest>();
            if (body?.Character is int fromBody)
            {
                if (fromBody <= 0)
                    throw new FormatException("character must be a positive integer id");
                return fromBody;
            }

            string? raw = request.QueryValue("character");
            if (string.IsNullOrEmpty(raw))
                return 0;
            if (!int.TryParse(raw, NumberStyles.None, CultureInfo.InvariantCulture, out int parsed)
                || parsed <= 0)
                throw new FormatException("character must be a positive integer id");
            return parsed;
        }

        private static RunOutcome RunOnGameThread(ProbeRegistry registry, int requested)
        {
            var outcome = new RunOutcome();
            Character target;
            if (requested > 0)
            {
                target = Characters.ById(requested);
                if (!target.IsValid)
                {
                    outcome.Error = "no live character with id " + requested;
                    return outcome;
                }
            }
            else
            {
                target = FindPlayer();
                if (!target.IsValid)
                {
                    outcome.Error = "no active player character; pass character=<id>";
                    return outcome;
                }
            }

            foreach (Probe probe in registry.Probes)
            {
                ProbeResult result;
                if (probe.NeedsCharacter)
                {
                    result = target.InScope(() => RunSafe(probe, new ProbeContext(target)));
                    if (result is null)
                        result = ProbeResult.Fail("character scope was refused (needs the live game)");
                }
                else
                {
                    result = RunSafe(probe, new ProbeContext(default));
                }
                outcome.Replies.Add(new ProbeReply
                {
                    Id = probe.Id,
                    Title = probe.Title,
                    Pass = result.Pass,
                    Detail = result.Detail,
                });
            }
            return outcome;
        }

        private static ProbeResult RunSafe(Probe probe, ProbeContext context)
        {
            try
            {
                return probe.Run(context) ?? ProbeResult.Fail("probe returned no result");
            }
            catch (Exception exception)
            {
                return ProbeResult.Fail("probe threw " + exception.GetType().Name + ": "
                    + exception.Message);
            }
        }

        private static Character FindPlayer()
        {
            foreach (CharacterId id in Characters.Ids)
            {
                Character candidate = Characters.ById(id);
                if (candidate.IsValid && candidate.IsAlive && !candidate.IsAi)
                    return candidate;
            }
            return default;
        }
    }
}
