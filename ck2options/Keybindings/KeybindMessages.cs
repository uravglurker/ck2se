using System;
using System.Text.Json;
using Ck2Net.Api;

namespace CK2Options.Keybindings
{
    /// <summary>Message types and payload mapping exchanged with the keybindings page.</summary>
    public static class KeybindMessages
    {
        public const string BootstrapType = "keybind-bootstrap";
        public const string RefreshType = "keybind-refresh";
        public const string CaptureType = "keybind-capture";
        public const string BeginCaptureType = "begin-capture";
        public const string CancelCaptureType = "cancel-capture";

        public static object BootstrapPayload() => new { version = 1 };

        /// <summary>The page arms capture with {actionId}; a missing or malformed payload is ignored.</summary>
        public static bool TryParseCaptureRequest(string? json, out string actionId)
        {
            actionId = string.Empty;
            if (string.IsNullOrWhiteSpace(json))
                return false;
            try
            {
                using JsonDocument document = JsonDocument.Parse(json);
                if (document.RootElement.ValueKind != JsonValueKind.Object)
                    return false;
                if (!document.RootElement.TryGetProperty("actionId", out JsonElement element) ||
                    element.ValueKind != JsonValueKind.String)
                    return false;
                actionId = element.GetString() ?? string.Empty;
                return actionId.Length > 0;
            }
            catch (JsonException)
            {
                return false;
            }
        }

        /// <summary>The result the page's handleMessage reads: captured/cancelled/invalid, plus chord or error.</summary>
        public static CaptureReplyDto CaptureReply(
            string actionId,
            string chord,
            KeybindCaptureResult result,
            string? lastError)
        {
            switch (result)
            {
                case KeybindCaptureResult.Chosen:
                    return new CaptureReplyDto
                    {
                        ActionId = actionId ?? string.Empty,
                        Status = "captured",
                        Chord = chord ?? string.Empty,
                    };
                case KeybindCaptureResult.Cancelled:
                    return new CaptureReplyDto
                    {
                        ActionId = actionId ?? string.Empty,
                        Status = "cancelled",
                    };
                default:
                    return new CaptureReplyDto
                    {
                        ActionId = actionId ?? string.Empty,
                        Status = "invalid",
                        Error = string.IsNullOrWhiteSpace(lastError) ? "invalid chord" : lastError,
                    };
            }
        }

        public static CaptureReplyDto CaptureFailure(string actionId, string error)
        {
            return new CaptureReplyDto
            {
                ActionId = actionId ?? string.Empty,
                Status = "invalid",
                Error = string.IsNullOrWhiteSpace(error) ? "capture could not start" : error,
            };
        }

        public static string CaptureStartError(KeybindResult result, string? lastError)
        {
            string fallback = result switch
            {
                KeybindResult.Unavailable => KeybindErrors.UnavailableText,
                KeybindResult.CaptureBusy => "capture is already in progress",
                KeybindResult.NotFound => "unknown action",
                KeybindResult.NotAllowed => "the keybindings menu is not open",
                _ => "capture could not start",
            };
            return KeybindErrors.ErrorText(lastError, fallback);
        }
    }
}
