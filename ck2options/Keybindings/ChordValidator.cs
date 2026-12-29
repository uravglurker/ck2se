using System;
using System.Collections.Generic;
using System.Text;
using Ck2Net.Api;

namespace CK2Options.Keybindings
{
    /// <summary>The canonical chord grammar and its error text (design section 3.2/3.3), matching the page and preset gate.</summary>
    public static class ChordValidator
    {
        public const int MaxBytes = 48;

        private static readonly string[] ModifierOrder = { "CTRL", "ALT", "SHIFT" };
        private static readonly HashSet<string> KeyNames = BuildKeyNames();

        public static KeybindResult Validate(string? chord, string? toggleChord, out string? error)
        {
            error = null;
            string input = chord ?? string.Empty;
            if (Encoding.UTF8.GetByteCount(input) > MaxBytes)
            {
                error = "invalid chord: too long (max 48 bytes)";
                return KeybindResult.InvalidChord;
            }
            if (input.Length == 0)
                return KeybindResult.Ok;

            string[] tokens = input.Split('+');
            string keyToken = tokens[tokens.Length - 1];
            if (keyToken.Length == 0)
            {
                error = "invalid chord: a key is required after the modifiers";
                return KeybindResult.InvalidChord;
            }

            var seen = new bool[ModifierOrder.Length];
            int lastPosition = -1;
            for (int index = 0; index < tokens.Length - 1; index += 1)
            {
                string token = tokens[index];
                if (token.Length == 0)
                {
                    error = "invalid chord: a key is required after the modifiers";
                    return KeybindResult.InvalidChord;
                }
                int position = Array.IndexOf(ModifierOrder, token);
                if (position < 0)
                {
                    error = $"invalid chord: unknown modifier '{token}'";
                    return KeybindResult.InvalidChord;
                }
                if (seen[position])
                {
                    error = $"invalid chord: modifier '{token}' repeated";
                    return KeybindResult.InvalidChord;
                }
                if (position < lastPosition)
                {
                    error = "invalid chord: expected order CTRL+ALT+SHIFT+KEY";
                    return KeybindResult.InvalidChord;
                }
                seen[position] = true;
                lastPosition = position;
            }

            int keyModifierPosition = Array.IndexOf(ModifierOrder, keyToken);
            if (keyModifierPosition >= 0)
            {
                if (seen[keyModifierPosition])
                {
                    error = $"invalid chord: modifier '{keyToken}' repeated";
                    return KeybindResult.InvalidChord;
                }
                error = "invalid chord: a key is required after the modifiers";
                return KeybindResult.InvalidChord;
            }

            if (!KeyNames.Contains(keyToken))
            {
                if (keyToken.Length == 1 && keyToken[0] >= 'a' && keyToken[0] <= 'z')
                {
                    error = $"invalid chord: unknown key '{keyToken}' (key names are uppercase; SHIFT+{char.ToUpperInvariant(keyToken[0])} is a chord)";
                }
                else
                {
                    error = $"invalid chord: unknown key '{keyToken}'";
                }
                return KeybindResult.InvalidChord;
            }

            string toggle = (toggleChord ?? string.Empty).Trim();
            if (toggle.Length > 0 && string.Equals(input, toggle, StringComparison.Ordinal))
            {
                error = $"reserved: '{toggle}' is the menu toggle";
                return KeybindResult.Reserved;
            }
            return KeybindResult.Ok;
        }

        private static HashSet<string> BuildKeyNames()
        {
            var names = new HashSet<string>(StringComparer.Ordinal);
            for (int letter = 'A'; letter <= 'Z'; letter += 1)
                names.Add(((char)letter).ToString());
            for (int digit = '0'; digit <= '9'; digit += 1)
                names.Add(((char)digit).ToString());
            for (int number = 1; number <= 12; number += 1)
                names.Add("F" + number);
            foreach (string named in new[]
            {
                "ESCAPE", "ENTER", "SPACE", "TAB", "BACKSPACE", "DEL", "INSERT", "HOME", "END",
                "PAGE_UP", "PAGE_DOWN", "LEFT", "RIGHT", "UP", "DOWN", "KP_ENTER", "MINUS", "EQUALS",
                "LEFT_BRACKET", "RIGHT_BRACKET", "BACKSLASH", "SEMICOLON", "APOSTROPHE", "GRAVE",
                "COMMA", "PERIOD", "SLASH",
            })
            {
                names.Add(named);
            }
            return names;
        }
    }
}
