using System;
using System.Collections.Generic;
using Ck2Net.Api;

namespace CK2Options.Keybindings
{
    /// <summary>Route id grammar and preset apply validation, kept pure so tests can cover them without the game.</summary>
    public static class RouteIds
    {
        private const int MaxLength = 128;

        /// <summary>Action ids: [A-Za-z0-9_.].</summary>
        public static bool IsValidActionId(string? id) => IsValid(id, allowDash: false);

        /// <summary>Preset ids add '-': [A-Za-z0-9_.-].</summary>
        public static bool IsValidPresetId(string? id) => IsValid(id, allowDash: true);

        private static bool IsValid(string? id, bool allowDash)
        {
            if (string.IsNullOrEmpty(id) || id!.Length > MaxLength)
                return false;
            foreach (char character in id)
            {
                bool allowed = (character >= 'a' && character <= 'z') ||
                               (character >= 'A' && character <= 'Z') ||
                               (character >= '0' && character <= '9') ||
                               character == '_' || character == '.';
                if (allowDash && character == '-')
                    allowed = true;
                if (!allowed)
                    return false;
            }
            return true;
        }
    }

    /// <summary>Fail-closed preset apply validation: every binding id and chord is checked before any change.</summary>
    public static class PresetApply
    {
        public static bool Validate(
            PresetDefinition preset,
            IReadOnlyList<KeybindAction> actions,
            string? toggleChord,
            out string error)
        {
            error = string.Empty;
            var known = new HashSet<string>(StringComparer.Ordinal);
            foreach (KeybindAction action in actions)
                known.Add(action.Id);
            foreach (KeyValuePair<string, string> binding in preset.Bindings)
            {
                if (!known.Contains(binding.Key))
                {
                    error = $"unknown action '{binding.Key}'";
                    return false;
                }
            }
            foreach (KeyValuePair<string, string> binding in preset.Bindings)
            {
                KeybindResult result = ChordValidator.Validate(binding.Value, toggleChord, out string? chordError);
                if (result != KeybindResult.Ok)
                {
                    error = $"binding '{binding.Key}': {chordError}";
                    return false;
                }
            }
            return true;
        }
    }

    public static class KeybindErrors
    {
        public const string UnavailableText = "CK2KEYBIND is not available";

        public static string ErrorText(string? lastError, string fallback = UnavailableText) =>
            string.IsNullOrWhiteSpace(lastError) ? fallback : lastError!;

        /// <summary>Maps a keybind result to the route status codes in design section 8.4.</summary>
        public static HttpResult FromResult(KeybindResult result, string? lastError, string actionId)
        {
            string fallback = result switch
            {
                KeybindResult.InvalidChord => "invalid chord",
                KeybindResult.NotFound => $"unknown action '{actionId}'",
                KeybindResult.Reserved => "reserved chord",
                KeybindResult.CaptureBusy => "capture is already in progress",
                KeybindResult.Unavailable => UnavailableText,
                KeybindResult.Duplicate => "duplicate keybind",
                KeybindResult.NotAllowed => "the keybind change is not allowed",
                KeybindResult.Full => "the keybind table is full",
                _ => "the keybind change failed",
            };
            string message = ErrorText(lastError, fallback);
            return result switch
            {
                KeybindResult.InvalidChord => HttpResult.BadRequest(message),
                KeybindResult.NotFound => HttpResult.NotFound(message),
                KeybindResult.Reserved => HttpResult.Conflict(message),
                KeybindResult.CaptureBusy => HttpResult.Conflict(message),
                KeybindResult.Duplicate => HttpResult.Conflict(message),
                KeybindResult.Full => HttpResult.Conflict(message),
                KeybindResult.Unavailable => HttpResult.Unavailable(message),
                KeybindResult.NotAllowed => HttpResult.BadRequest(message),
                KeybindResult.Error => HttpResult.Error(message),
                _ => HttpResult.BadRequest(message),
            };
        }
    }
}
