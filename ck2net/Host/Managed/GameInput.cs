using System;
using System.Collections.Generic;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/input/key, /game/input/text and /game/input/mouse: synthetic SDL input through CK2KEYBIND on the game thread.</summary>
    internal static class GameInputEndpoint
    {
        private const int MaxKeyChars = 32;
        private const int MaxTextBytes = 1024;
        private const int MaxMouseClicks = 8;
        private const int MaxMouseWheelDelta = 32;
        private static readonly UTF8Encoding StrictUtf8 = new(false, true);

        private sealed class KeyRequest
        {
            public JsonElement Key { get; set; }

            public JsonElement Action { get; set; }

            public JsonElement Modifiers { get; set; }
        }

        private sealed class TextRequest
        {
            public JsonElement Text { get; set; }
        }

        private sealed class MouseRequest
        {
            public JsonElement X { get; set; }

            public JsonElement Y { get; set; }

            public JsonElement Action { get; set; }

            public JsonElement Button { get; set; }

            public JsonElement Clicks { get; set; }

            public JsonElement Delta { get; set; }
        }

        private sealed class MouseInjectReply
        {
            public bool Ok { get; init; } = true;

            public int X { get; init; }

            public int Y { get; init; }

            public string Action { get; init; } = "click";

            public string Button { get; init; } = "left";

            public uint Clicks { get; init; } = 1;

            public int Delta { get; init; }

            public uint Events { get; init; }

            public uint Scheduled { get; init; }

            public int RenderWidth { get; init; }

            public int RenderHeight { get; init; }

            public bool PointerActive { get; init; }
        }

        private sealed class InjectEventsReply
        {
            public uint Keydown { get; init; }

            public uint Keyup { get; init; }

            public uint Text { get; init; }
        }

        private sealed class KeyInjectReply
        {
            public bool Ok { get; init; } = true;

            public string Key { get; init; } = string.Empty;

            public string Action { get; init; } = "tap";

            public IReadOnlyList<string> Modifiers { get; init; } = Array.Empty<string>();

            public uint Scancode { get; init; }

            public InjectEventsReply Events { get; init; } = new();

            public uint ScheduledKeyups { get; init; }

            public bool Character { get; init; }
        }

        private sealed class TextInjectReply
        {
            public bool Ok { get; init; } = true;

            public string Text { get; init; } = string.Empty;

            public InjectEventsReply Events { get; init; } = new();
        }

        internal static async Task<HttpResult> HandleKeyAsync(HttpRequest request)
        {
            KeyRequest? body = request.Body<KeyRequest>();
            if (body == null)
                return HttpResult.BadRequest(
                    "request body is required: {\"key\":\"F10\",\"action\":\"tap|down|up\",\"modifiers\":[]}");
            if (body.Key.ValueKind == JsonValueKind.Undefined || body.Key.ValueKind == JsonValueKind.Null)
                return HttpResult.BadRequest("key is required");
            if (body.Key.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("key must be a string");
            string key = body.Key.GetString() ?? string.Empty;
            if (key.Length == 0)
                return HttpResult.BadRequest("key is required");
            if (key.Length > MaxKeyChars)
                return HttpResult.BadRequest("key is too long (max 32 bytes)");
            foreach (char c in key)
            {
                if (c < 0x20 || c > 0x7e)
                    return HttpResult.BadRequest("key must be printable ASCII");
            }

            KeybindInjectAction action = KeybindInjectAction.Tap;
            if (body.Action.ValueKind != JsonValueKind.Undefined &&
                body.Action.ValueKind != JsonValueKind.Null)
            {
                if (body.Action.ValueKind != JsonValueKind.String)
                    return HttpResult.BadRequest("action must be tap, down or up");
                string actionText = body.Action.GetString() ?? string.Empty;
                switch (actionText)
                {
                    case "tap":
                        action = KeybindInjectAction.Tap;
                        break;
                    case "down":
                        action = KeybindInjectAction.Down;
                        break;
                    case "up":
                        action = KeybindInjectAction.Up;
                        break;
                    default:
                        return HttpResult.BadRequest("action must be tap, down or up");
                }
            }

            KeybindInjectModifier modifiers = KeybindInjectModifier.None;
            if (body.Modifiers.ValueKind != JsonValueKind.Undefined &&
                body.Modifiers.ValueKind != JsonValueKind.Null)
            {
                if (body.Modifiers.ValueKind != JsonValueKind.Array)
                    return HttpResult.BadRequest("modifiers must be an array of ctrl, shift or alt");
                foreach (JsonElement item in body.Modifiers.EnumerateArray())
                {
                    if (item.ValueKind != JsonValueKind.String)
                        return HttpResult.BadRequest("modifiers must contain only ctrl, shift or alt");
                    switch (item.GetString())
                    {
                        case "ctrl":
                            modifiers |= KeybindInjectModifier.Ctrl;
                            break;
                        case "shift":
                            modifiers |= KeybindInjectModifier.Shift;
                            break;
                        case "alt":
                            modifiers |= KeybindInjectModifier.Alt;
                            break;
                        default:
                            return HttpResult.BadRequest("modifiers must contain only ctrl, shift or alt");
                    }
                }
            }

            KeybindInjectOutcome outcome = await request.OnGameThread(
                () => InjectKeyOnGameThread(key, action, modifiers)).ConfigureAwait(false);
            switch (outcome.Result)
            {
                case KeybindInjectResult.Ok:
                    return HttpResult.Ok(new KeyInjectReply
                    {
                        Key = key,
                        Action = ActionName(action),
                        Modifiers = ModifierNames(modifiers),
                        Scancode = outcome.Scancode,
                        Events = new InjectEventsReply
                        {
                            Keydown = outcome.KeydownEvents,
                            Keyup = outcome.KeyupEvents,
                            Text = outcome.TextEvents,
                        },
                        ScheduledKeyups = outcome.ScheduledKeyups,
                        Character = outcome.IsCharacter,
                    });
                case KeybindInjectResult.InvalidKey:
                case KeybindInjectResult.InvalidText:
                    return HttpResult.BadRequest(ErrorText(outcome, "the synthetic key is invalid"));
                default:
                    return HttpResult.Unavailable(ErrorText(outcome, "synthetic key injection is unavailable"));
            }
        }

        internal static async Task<HttpResult> HandleTextAsync(HttpRequest request)
        {
            TextRequest? body = request.Body<TextRequest>();
            if (body == null)
                return HttpResult.BadRequest("request body is required: {\"text\":\"...\"}");
            if (body.Text.ValueKind == JsonValueKind.Undefined || body.Text.ValueKind == JsonValueKind.Null)
                return HttpResult.BadRequest("text is required");
            if (body.Text.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("text must be a string");
            string text = body.Text.GetString() ?? string.Empty;
            if (text.Length == 0)
                return HttpResult.BadRequest("text is required");
            if (text.IndexOf('\0') >= 0)
                return HttpResult.BadRequest("text must not contain NUL");
            int byteCount;
            try
            {
                byteCount = StrictUtf8.GetByteCount(text);
            }
            catch (EncoderFallbackException)
            {
                return HttpResult.BadRequest("text is not valid UTF-8");
            }
            if (byteCount > MaxTextBytes)
                return HttpResult.BadRequest("text is too long (max 1024 bytes)");

            KeybindInjectOutcome outcome = await request.OnGameThread(
                () => InjectTextOnGameThread(text)).ConfigureAwait(false);
            switch (outcome.Result)
            {
                case KeybindInjectResult.Ok:
                    return HttpResult.Ok(new TextInjectReply
                    {
                        Text = text,
                        Events = new InjectEventsReply
                        {
                            Keydown = outcome.KeydownEvents,
                            Keyup = outcome.KeyupEvents,
                            Text = outcome.TextEvents,
                        },
                    });
                case KeybindInjectResult.InvalidKey:
                case KeybindInjectResult.InvalidText:
                    return HttpResult.BadRequest(ErrorText(outcome, "the synthetic text is invalid"));
                default:
                    return HttpResult.Unavailable(ErrorText(outcome, "synthetic text injection is unavailable"));
            }
        }

        internal static async Task<HttpResult> HandleMouseAsync(HttpRequest request)
        {
            MouseRequest? body = request.Body<MouseRequest>();
            if (body == null)
                return HttpResult.BadRequest(
                    "request body is required: {\"x\":0,\"y\":0,\"action\":\"click\"}");
            if (body.X.ValueKind == JsonValueKind.Undefined || body.X.ValueKind == JsonValueKind.Null)
                return HttpResult.BadRequest("x is required");
            if (body.X.ValueKind != JsonValueKind.Number || !body.X.TryGetInt32(out int x))
                return HttpResult.BadRequest("x must be an integer");
            if (x < 0)
                return HttpResult.BadRequest("x must not be negative");
            if (body.Y.ValueKind == JsonValueKind.Undefined || body.Y.ValueKind == JsonValueKind.Null)
                return HttpResult.BadRequest("y is required");
            if (body.Y.ValueKind != JsonValueKind.Number || !body.Y.TryGetInt32(out int y))
                return HttpResult.BadRequest("y must be an integer");
            if (y < 0)
                return HttpResult.BadRequest("y must not be negative");

            KeybindMouseAction action = KeybindMouseAction.Click;
            if (body.Action.ValueKind != JsonValueKind.Undefined &&
                body.Action.ValueKind != JsonValueKind.Null)
            {
                if (body.Action.ValueKind != JsonValueKind.String)
                    return HttpResult.BadRequest("action must be move, click, down, up or wheel");
                switch (body.Action.GetString())
                {
                    case "move":
                        action = KeybindMouseAction.Move;
                        break;
                    case "click":
                        action = KeybindMouseAction.Click;
                        break;
                    case "down":
                        action = KeybindMouseAction.Down;
                        break;
                    case "up":
                        action = KeybindMouseAction.Up;
                        break;
                    case "wheel":
                        action = KeybindMouseAction.Wheel;
                        break;
                    default:
                        return HttpResult.BadRequest("action must be move, click, down, up or wheel");
                }
            }

            KeybindMouseButton button = KeybindMouseButton.Left;
            if (body.Button.ValueKind != JsonValueKind.Undefined &&
                body.Button.ValueKind != JsonValueKind.Null)
            {
                if (body.Button.ValueKind != JsonValueKind.String)
                    return HttpResult.BadRequest("button must be left, right or middle");
                switch (body.Button.GetString())
                {
                    case "left":
                        button = KeybindMouseButton.Left;
                        break;
                    case "right":
                        button = KeybindMouseButton.Right;
                        break;
                    case "middle":
                        button = KeybindMouseButton.Middle;
                        break;
                    default:
                        return HttpResult.BadRequest("button must be left, right or middle");
                }
            }

            int clicks = 1;
            if (body.Clicks.ValueKind != JsonValueKind.Undefined &&
                body.Clicks.ValueKind != JsonValueKind.Null)
            {
                if (body.Clicks.ValueKind != JsonValueKind.Number ||
                    !body.Clicks.TryGetInt32(out clicks) || clicks < 1 || clicks > MaxMouseClicks)
                    return HttpResult.BadRequest("clicks must be an integer from 1 to 8");
            }

            int delta = 0;
            if (body.Delta.ValueKind != JsonValueKind.Undefined &&
                body.Delta.ValueKind != JsonValueKind.Null)
            {
                if (body.Delta.ValueKind != JsonValueKind.Number ||
                    !body.Delta.TryGetInt32(out delta) ||
                    delta < -MaxMouseWheelDelta || delta > MaxMouseWheelDelta)
                    return HttpResult.BadRequest("delta must be an integer from -32 to 32");
            }
            if (action == KeybindMouseAction.Wheel && delta == 0)
                return HttpResult.BadRequest("delta must be a non-zero integer for wheel");

            KeybindInjectOutcome outcome = await request.OnGameThread(
                () => InjectMouseOnGameThread(x, y, action, button, (uint)clicks, delta))
                .ConfigureAwait(false);
            switch (outcome.Result)
            {
                case KeybindInjectResult.Ok:
                    return HttpResult.Ok(new MouseInjectReply
                    {
                        X = outcome.MouseX,
                        Y = outcome.MouseY,
                        Action = MouseActionName(action),
                        Button = MouseButtonName(button),
                        Clicks = (uint)clicks,
                        Delta = delta,
                        Events = outcome.MouseEvents,
                        Scheduled = outcome.MouseScheduled,
                        RenderWidth = outcome.RenderWidth,
                        RenderHeight = outcome.RenderHeight,
                        PointerActive = outcome.PointerActive,
                    });
                case KeybindInjectResult.InvalidKey:
                case KeybindInjectResult.InvalidText:
                case KeybindInjectResult.InvalidPointer:
                case KeybindInjectResult.OutOfBounds:
                    return HttpResult.BadRequest(ErrorText(outcome, "the synthetic mouse input is invalid"));
                default:
                    return HttpResult.Unavailable(
                        ErrorText(outcome, "synthetic mouse injection is unavailable"));
            }
        }

        private static KeybindInjectOutcome InjectKeyOnGameThread(string key,
            KeybindInjectAction action, KeybindInjectModifier modifiers)
        {
            if (KeybindBackend.Current is IKeybindInputBackend backend)
                return backend.InjectKey(key, action, modifiers);
            return KeybindInjectOutcome.Refused(KeybindInjectResult.Unavailable,
                KeybindBackend.Current.LastError ?? "the keybind runtime is not available");
        }

        private static KeybindInjectOutcome InjectTextOnGameThread(string text)
        {
            if (KeybindBackend.Current is IKeybindInputBackend backend)
                return backend.InjectText(text);
            return KeybindInjectOutcome.Refused(KeybindInjectResult.Unavailable,
                KeybindBackend.Current.LastError ?? "the keybind runtime is not available");
        }

        private static KeybindInjectOutcome InjectMouseOnGameThread(int x, int y,
            KeybindMouseAction action, KeybindMouseButton button, uint clicks, int delta)
        {
            if (KeybindBackend.Current is IKeybindInputBackend backend)
                return backend.InjectMouse(x, y, action, button, clicks, delta);
            return KeybindInjectOutcome.Refused(KeybindInjectResult.Unavailable,
                KeybindBackend.Current.LastError ?? "the keybind runtime is not available");
        }

        private static string ActionName(KeybindInjectAction action) => action switch
        {
            KeybindInjectAction.Down => "down",
            KeybindInjectAction.Up => "up",
            _ => "tap",
        };

        private static IReadOnlyList<string> ModifierNames(KeybindInjectModifier modifiers)
        {
            var names = new List<string>(3);
            if ((modifiers & KeybindInjectModifier.Ctrl) != 0)
                names.Add("ctrl");
            if ((modifiers & KeybindInjectModifier.Shift) != 0)
                names.Add("shift");
            if ((modifiers & KeybindInjectModifier.Alt) != 0)
                names.Add("alt");
            return names;
        }

        private static string MouseActionName(KeybindMouseAction action) => action switch
        {
            KeybindMouseAction.Move => "move",
            KeybindMouseAction.Down => "down",
            KeybindMouseAction.Up => "up",
            KeybindMouseAction.Wheel => "wheel",
            _ => "click",
        };

        private static string MouseButtonName(KeybindMouseButton button) => button switch
        {
            KeybindMouseButton.Right => "right",
            KeybindMouseButton.Middle => "middle",
            _ => "left",
        };

        private static string ErrorText(KeybindInjectOutcome outcome, string fallback) =>
            string.IsNullOrEmpty(outcome.Error) ? fallback : outcome.Error;
    }
}
