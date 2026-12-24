using System.Collections.Generic;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/events/active: lists displayed events waiting for an option from the live rendered state.</summary>
    internal static class GameEventsActiveEndpoint
    {
        private sealed class ActiveEventCharacterReply
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;
        }

        private sealed class ActiveEventOptionReply
        {
            public int Index { get; set; }

            public string Text { get; set; } = string.Empty;

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Tooltip { get; set; }
        }

        private sealed class ActiveEventReply
        {
            public string Id { get; set; } = string.Empty;

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Event { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? EventId { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Kind { get; set; }

            public string Title { get; set; } = string.Empty;

            public string Description { get; set; } = string.Empty;

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public ActiveEventCharacterReply? Character { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? Province { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? WindowVariant { get; set; }

            public List<ActiveEventOptionReply> Options { get; set; } = new();
        }

        private sealed class ActiveEventsReply
        {
            public bool Ok { get; set; }

            public List<ActiveEventReply> Events { get; set; } = new();
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            bool includeTooltips = false;
            string? tooltipsText = request.QueryValue("tooltips");
            if (tooltipsText != null)
            {
                if (IsTrueToken(tooltipsText))
                    includeTooltips = true;
                else if (IsFalseToken(tooltipsText))
                    includeTooltips = false;
                else
                    return HttpResult.BadRequest("tooltips must be true or false");
            }

            ActiveEventsReadResult read = await request
                .OnGameThread(() => Ck2NetRuntime.ReadActiveEvents(includeTooltips))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case ActiveEventsStatus.Ok:
                    break;
                case ActiveEventsStatus.Launcher:
                case ActiveEventsStatus.MainMenu:
                case ActiveEventsStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(read.Status)})");
                case ActiveEventsStatus.BufferTooSmall:
                    return HttpResult.Unavailable(
                        "the active event list is too large to read");
                case ActiveEventsStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "active events could not be read: the engine is unavailable");
                default:
                    return HttpResult.Error("active events returned an unknown status");
            }

            var reply = new ActiveEventsReply { Ok = true };
            foreach (ActiveEventSnapshot snapshot in read.Events)
            {
                var item = new ActiveEventReply
                {
                    Id = snapshot.Id,
                    Event = snapshot.Event,
                    EventId = snapshot.EventId,
                    Kind = KindName(snapshot.Kind),
                    Title = snapshot.Title,
                    Description = snapshot.Description,
                    Province = snapshot.Province,
                    WindowVariant = snapshot.WindowVariant,
                };
                if (snapshot.Character != null)
                    item.Character = new ActiveEventCharacterReply
                    {
                        Id = snapshot.Character.Id,
                        Name = snapshot.Character.Name,
                    };
                foreach (ActiveEventOptionSnapshot option in snapshot.Options)
                    item.Options.Add(new ActiveEventOptionReply
                    {
                        Index = option.Index,
                        Text = option.Text,
                        Tooltip = option.Tooltip,
                    });
                reply.Events.Add(item);
            }
            return HttpResult.Ok(reply);
        }

        private static bool IsTrueToken(string text) =>
            string.Equals(text, "true", System.StringComparison.OrdinalIgnoreCase) || text == "1";

        private static bool IsFalseToken(string text) =>
            string.Equals(text, "false", System.StringComparison.OrdinalIgnoreCase) || text == "0";

        private static string? KindName(int? kind) => kind switch
        {
            0 => "character",
            1 => "long_character",
            2 => "narrative",
            3 => "letter",
            4 => "province",
            5 => "diploresponse",
            6 => "unit",
            7 => "society_quest",
            _ => null,
        };

        private static string PhaseName(ActiveEventsStatus status) => status switch
        {
            ActiveEventsStatus.Launcher => "launcher",
            ActiveEventsStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };
    }
}
