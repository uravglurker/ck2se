using System;
using System.Globalization;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/event/{namespace}/{id}: fires namespace.id for the active player or the body's target character, with the controller choosing the 5th argument, on the game thread.</summary>
    internal static class EventFireEndpoint
    {
        private sealed class EventFireRequest
        {
            public JsonElement Character { get; set; }

            public JsonElement Controller { get; set; }
        }

        private const string ControllerError = "controller must be auto, player or ai";

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            string namespaceName = request.RouteValue("namespace") ?? string.Empty;
            string idText = request.RouteValue("id") ?? string.Empty;
            if (namespaceName.Length == 0)
                return HttpResult.BadRequest("the event namespace is required");
            if (!IsDecimalOrdinal(idText, out int ordinal))
                return HttpResult.BadRequest("event id must be decimal digits");

            int characterId = 0;
            EventFireRequest? body = request.Body<EventFireRequest>();
            if (body?.Character.ValueKind == JsonValueKind.Number)
            {
                if (!TryPositiveInt(body.Character, out characterId))
                    return HttpResult.BadRequest("character must be a positive integer id");
            }
            else if (body != null && body.Character.ValueKind != JsonValueKind.Undefined &&
                     body.Character.ValueKind != JsonValueKind.Null)
            {
                return HttpResult.BadRequest("character must be a positive integer id");
            }

            int controller = 0;
            if (body != null && body.Controller.ValueKind != JsonValueKind.Undefined &&
                body.Controller.ValueKind != JsonValueKind.Null)
            {
                if (body.Controller.ValueKind != JsonValueKind.String)
                    return HttpResult.BadRequest(ControllerError);
                string? controllerName = body.Controller.GetString();
                if (string.Equals(controllerName, "auto", StringComparison.Ordinal))
                    controller = 0;
                else if (string.Equals(controllerName, "player", StringComparison.Ordinal))
                    controller = 1;
                else if (string.Equals(controllerName, "ai", StringComparison.Ordinal))
                    controller = 2;
                else
                    return HttpResult.BadRequest(ControllerError);
            }

            string eventName = namespaceName + "." + ordinal.ToString(CultureInfo.InvariantCulture);
            EventFireResult result = await request
                .OnGameThread(() => Ck2NetRuntime.FireEventWithController(eventName, characterId, controller))
                .ConfigureAwait(false);
            switch (result.Status)
            {
                case EventFireStatus.Fired:
                    return HttpResult.Ok(new { ok = true, @event = eventName, character = result.CharacterId });
                case EventFireStatus.Launcher:
                case EventFireStatus.MainMenu:
                case EventFireStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(result.Status)})");
                case EventFireStatus.NoSuchEvent:
                    return HttpResult.NotFound($"no event named {eventName}");
                case EventFireStatus.CharacterNotFound:
                    return HttpResult.NotFound($"no live character with id {characterId}");
                case EventFireStatus.PlayerUnavailable:
                    return HttpResult.Conflict("the player character is not available");
                case EventFireStatus.NotFireable:
                    return HttpResult.Conflict($"event {eventName} cannot be fired by this route");
                case EventFireStatus.InvalidRequest:
                    return HttpResult.BadRequest("character must be a positive integer id");
                case EventFireStatus.EngineUnavailable:
                case EventFireStatus.Faulted:
                    return HttpResult.Unavailable(
                        $"event {eventName} could not be fired: the event engine is unavailable");
                default:
                    return HttpResult.Error("event fire returned an unknown status");
            }
        }

        private static bool IsDecimalOrdinal(string text, out int value)
        {
            value = 0;
            if (text.Length == 0 || text.Length > 10)
                return false;
            for (int index = 0; index < text.Length; ++index)
            {
                char c = text[index];
                if (c < '0' || c > '9')
                    return false;
            }
            return int.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out value);
        }

        private static bool TryPositiveInt(JsonElement element, out int value)
        {
            value = 0;
            if (element.ValueKind != JsonValueKind.Number || !element.TryGetInt32(out int parsed) ||
                parsed <= 0)
                return false;
            if (!string.Equals(element.GetRawText(),
                    parsed.ToString(CultureInfo.InvariantCulture), StringComparison.Ordinal))
                return false;
            value = parsed;
            return true;
        }

        private static string PhaseName(EventFireStatus status) => status switch
        {
            EventFireStatus.Launcher => "launcher",
            EventFireStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };
    }
}
