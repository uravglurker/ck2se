using System.Globalization;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/events/choice: selects one displayed option on a displayed event by id.</summary>
    internal static class GameEventsChoiceEndpoint
    {
        private sealed class ChoiceRequest
        {
            public JsonElement Event { get; set; }

            public JsonElement Option { get; set; }
        }

        private sealed class ChoiceReply
        {
            public bool Ok { get; set; }

            public string Event { get; set; } = string.Empty;
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            ChoiceRequest? body = request.Body<ChoiceRequest>();
            if (body == null)
                return HttpResult.BadRequest(
                    "request body is required: {\"event\":\"<id from /game/events/active>\",\"option\":<0-based index>}");

            if (body.Event.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("event must be a non-empty string");
            string? eventId = body.Event.GetString();
            if (string.IsNullOrEmpty(eventId))
                return HttpResult.BadRequest("event must be a non-empty string");

            if (body.Option.ValueKind != JsonValueKind.Number ||
                !TryInteger(body.Option, out int option) || option < 0)
                return HttpResult.BadRequest("option must be a non-negative integer");

            ActiveEventChoiceStatus status = await request
                .OnGameThread(() => Ck2NetRuntime.SelectActiveEventOption(eventId, option))
                .ConfigureAwait(false);
            switch (status)
            {
                case ActiveEventChoiceStatus.Selected:
                    return HttpResult.Ok(new ChoiceReply { Ok = true, Event = eventId });
                case ActiveEventChoiceStatus.Launcher:
                case ActiveEventChoiceStatus.MainMenu:
                case ActiveEventChoiceStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(status)})");
                case ActiveEventChoiceStatus.Stale:
                    return HttpResult.NotFound(
                        $"no active event with id {eventId} (unknown or already answered)");
                case ActiveEventChoiceStatus.OutOfRange:
                    return HttpResult.BadRequest(
                        $"option {option} is out of range for event {eventId}");
                case ActiveEventChoiceStatus.Engine:
                    return HttpResult.Unavailable(
                        $"event {eventId} could not be answered: the engine is unavailable or refused the choice");
                default:
                    return HttpResult.Error("event choice returned an unknown status");
            }
        }

        // Plain JSON integers only: "0", "-1", not 1.0 or 1e0.
        private static bool TryInteger(JsonElement element, out int value)
        {
            value = 0;
            if (element.ValueKind != JsonValueKind.Number || !element.TryGetInt32(out int parsed))
                return false;
            if (!string.Equals(element.GetRawText(),
                    parsed.ToString(CultureInfo.InvariantCulture), System.StringComparison.Ordinal))
                return false;
            value = parsed;
            return true;
        }

        private static string PhaseName(ActiveEventChoiceStatus status) => status switch
        {
            ActiveEventChoiceStatus.Launcher => "launcher",
            ActiveEventChoiceStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };
    }
}
