using System;
using System.Globalization;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/time: pause/resume, speed 1..5 and a one-shot auto-pause date, validated before any game work.</summary>
    internal static class GameTimeEndpoint
    {
        // The engine's calendar: 365-day years and the twelve month lengths (0x140362B00#L102-L110).
        private static readonly int[] MonthDays = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

        private sealed class GameTimeRequest
        {
            public JsonElement Pause { get; set; }

            public JsonElement Speed { get; set; }

            public JsonElement PauseOn { get; set; }
        }

        private sealed class GameTimeReply
        {
            public bool Ok { get; set; }

            public bool Paused { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public bool? PausedByEvent { get; set; }

            public int Speed { get; set; }

            public string? PauseOn { get; set; }
        }

        private sealed class GameTimeRead
        {
            internal GameTimeRead(GameTimeResult result, GameStatusSnapshot status)
            {
                Result = result;
                Status = status;
            }

            internal GameTimeResult Result { get; }

            internal GameStatusSnapshot Status { get; }
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            GameTimeRequest? body = request.Body<GameTimeRequest>();
            if (body == null)
                return HttpResult.BadRequest(
                    "request body is required: supply at least one of pause, speed or pauseOn");

            bool? pause = null;
            if (body.Pause.ValueKind != JsonValueKind.Undefined)
            {
                if (body.Pause.ValueKind == JsonValueKind.True)
                    pause = true;
                else if (body.Pause.ValueKind == JsonValueKind.False)
                    pause = false;
                else
                    return HttpResult.BadRequest("pause must be a boolean");
            }

            int? speed = null;
            if (body.Speed.ValueKind != JsonValueKind.Undefined)
            {
                if (!TryInteger(body.Speed, out int value) || value < 1 || value > 5)
                    return HttpResult.BadRequest("speed must be an integer between 1 and 5");
                speed = value;
            }

            int? pauseOn = null;
            if (body.PauseOn.ValueKind != JsonValueKind.Undefined)
            {
                if (body.PauseOn.ValueKind == JsonValueKind.Null)
                {
                    pauseOn = 0;
                }
                else if (body.PauseOn.ValueKind == JsonValueKind.String)
                {
                    string? text = body.PauseOn.GetString();
                    if (string.IsNullOrEmpty(text))
                    {
                        pauseOn = 0;
                    }
                    else if (TryParseDate(text, out int date))
                    {
                        pauseOn = date;
                    }
                    else
                    {
                        return HttpResult.BadRequest("pauseOn must be a valid YYYYMMDD date");
                    }
                }
                else
                {
                    return HttpResult.BadRequest("pauseOn must be a YYYYMMDD date string or null");
                }
            }

            if (!pause.HasValue && !speed.HasValue && !pauseOn.HasValue)
                return HttpResult.BadRequest("at least one of pause, speed or pauseOn is required");

            GameTimeRead read = await request
                .OnGameThread(() =>
                {
                    GameTimeResult written = Ck2NetRuntime.WriteGameTime(pause, speed, pauseOn);
                    // Publishes the post-write read, so a GET /game/status falling back to the
                    // last snapshot right after the 200 reply still reports the new paused/speed.
                    GameStatusSnapshot status = written.Status == GameTimeStatus.Applied
                        ? GameStatusEndpoint.ReadAndPublishOnGameThread()
                        : GameStatusSnapshot.Unknown;
                    return new GameTimeRead(written, status);
                })
                .ConfigureAwait(false);
            GameTimeResult result = read.Result;
            switch (result.Status)
            {
                case GameTimeStatus.Applied:
                    return HttpResult.Ok(new GameTimeReply
                    {
                        Ok = true,
                        // The route reports the effective state: clearing the pause byte while a
                        // waiting event stops time answers paused:true+pausedByEvent:true and the
                        // time starts once the events are dismissed.
                        Paused = read.Status.Paused ?? result.Paused,
                        PausedByEvent = read.Status.PausedByEvent,
                        Speed = result.Speed,
                        PauseOn = result.PauseOn.HasValue
                            ? result.PauseOn.Value.ToString("D8", CultureInfo.InvariantCulture)
                            : null,
                    });
                case GameTimeStatus.Launcher:
                case GameTimeStatus.MainMenu:
                case GameTimeStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(result.Status)})");
                case GameTimeStatus.Refused:
                    return HttpResult.BadRequest("the game refused the time request");
                case GameTimeStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "game time could not be updated: the game state is unavailable");
                default:
                    return HttpResult.Error("game time returned an unknown status");
            }
        }

        // A JSON integer in plain form: fractional or exponent spellings such as 3.0 or 3e0 are not integers here.
        private static bool TryInteger(JsonElement element, out int value)
        {
            value = 0;
            if (element.ValueKind != JsonValueKind.Number || !element.TryGetInt32(out int parsed))
                return false;
            if (!string.Equals(element.GetRawText(),
                    parsed.ToString(CultureInfo.InvariantCulture), StringComparison.Ordinal))
                return false;
            value = parsed;
            return true;
        }

        private static bool TryParseDate(string text, out int date)
        {
            date = 0;
            if (text.Length != 8)
                return false;
            for (int index = 0; index < 8; ++index)
            {
                if (text[index] < '0' || text[index] > '9')
                    return false;
            }
            int year = Digits(text, 0, 4);
            int month = Digits(text, 4, 2);
            int day = Digits(text, 6, 2);
            if (year < 1 || year > 9999 || month < 1 || month > 12)
                return false;
            if (day < 1 || day > MonthDays[month - 1])
                return false;
            date = year * 10000 + month * 100 + day;
            return true;
        }

        private static int Digits(string text, int start, int length)
        {
            int value = 0;
            for (int index = 0; index < length; ++index)
                value = value * 10 + (text[start + index] - '0');
            return value;
        }

        private static string PhaseName(GameTimeStatus status) => status switch
        {
            GameTimeStatus.Launcher => "launcher",
            GameTimeStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };
    }
}
