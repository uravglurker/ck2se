using System;
using System.Text.Json.Serialization;
using System.Threading;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/status: a game-thread read through the pump dispatcher, falling back to the last copied snapshot.</summary>
    internal static class GameStatusEndpoint
    {
        // A healthy pump ticks every frame; waiting longer here only delays a fallback to the last snapshot.
        internal static readonly TimeSpan GameThreadWait =
            TestTimeoutScale.Scale(TimeSpan.FromMilliseconds(250));

        private sealed class GameStatusRead
        {
            internal GameStatusRead(long sequence, GameStatusSnapshot snapshot)
            {
                Sequence = sequence;
                Snapshot = snapshot;
            }

            internal long Sequence { get; }

            internal GameStatusSnapshot Snapshot { get; }
        }

        private sealed class PublishedSnapshot
        {
            internal PublishedSnapshot(long sequence, GameStatusSnapshot snapshot)
            {
                Sequence = sequence;
                Snapshot = snapshot;
            }

            internal long Sequence { get; }

            internal GameStatusSnapshot Snapshot { get; }
        }

        private static long s_sequence;
        private static PublishedSnapshot? s_last;

        private static void Publish(GameStatusRead read)
        {
            while (true)
            {
                PublishedSnapshot? current = Volatile.Read(ref s_last);
                if (current != null && current.Sequence >= read.Sequence)
                    return;
                var next = new PublishedSnapshot(read.Sequence, read.Snapshot);
                if (ReferenceEquals(Interlocked.CompareExchange(ref s_last, next, current), current))
                    return;
            }
        }

        private static GameStatusSnapshot ReadLast() =>
            Volatile.Read(ref s_last)?.Snapshot ?? GameStatusSnapshot.Unknown;

        // Runs on the game thread: the sequence is taken and published in read order, so a job
        // that changed session state (POST /game/character/{id}/play, POST /game/time,
        // POST /game/load, POST /game/return-to-menu) updates the fallback snapshot before it
        // answers, and a stalled status read cannot show the previous state.
        internal static GameStatusSnapshot ReadAndPublishOnGameThread()
        {
            GameStatusSnapshot snapshot = Ck2NetRuntime.ReadGameStatus();
            Publish(new GameStatusRead(Interlocked.Increment(ref s_sequence), snapshot));
            return snapshot;
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            GameStatusSnapshot status;
            try
            {
                status = await request.OnGameThread(ReadAndPublishOnGameThread, GameThreadWait)
                    .ConfigureAwait(false);
            }
            catch (GameThreadUnavailableException)
            {
                status = ReadLast();
            }
            return HttpResult.Ok(GameStatusReply.From(status));
        }
    }

    internal sealed class PlayerStatusReply
    {
        public int Id { get; set; }

        public string Name { get; set; } = string.Empty;
    }

    internal sealed class GameStatusReply
    {
        public string Phase { get; set; } = "unknown";

        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public bool? Paused { get; set; }

        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public bool? PausedByEvent { get; set; }

        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public int? Speed { get; set; }

        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public string? Date { get; set; }

        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public PlayerStatusReply? Player { get; set; }

        internal static GameStatusReply From(GameStatusSnapshot status)
        {
            var reply = new GameStatusReply
            {
                Phase = status.Phase switch
                {
                    GamePhase.Launcher => "launcher",
                    GamePhase.MainMenu => "mainMenu",
                    GamePhase.InGame => "inGame",
                    _ => "unknown",
                },
            };
            if (status.Phase != GamePhase.InGame)
                return reply;
            reply.Paused = status.Paused;
            reply.PausedByEvent = status.PausedByEvent;
            reply.Speed = status.Speed;
            reply.Date = status.Date;
            if (status.PlayerId.HasValue && status.PlayerName != null)
                reply.Player = new PlayerStatusReply { Id = status.PlayerId.Value, Name = status.PlayerName };
            return reply;
        }
    }
}
