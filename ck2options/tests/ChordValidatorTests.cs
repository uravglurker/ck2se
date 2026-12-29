using CK2Options.Keybindings;
using Ck2Net.Api;
using Xunit;

namespace CK2Options.Tests
{
    public sealed class ChordValidatorTests
    {
        [Theory]
        [InlineData("")]
        [InlineData("W")]
        [InlineData("1")]
        [InlineData("F10")]
        [InlineData("F12")]
        [InlineData("ESCAPE")]
        [InlineData("PAGE_DOWN")]
        [InlineData("CTRL+ALT+SHIFT+W")]
        [InlineData("SHIFT+SLASH")]
        [InlineData("ALT+KP_ENTER")]
        public void AcceptsCanonicalChords(string chord)
        {
            KeybindResult result = ChordValidator.Validate(chord, "CTRL+M", out string? error);
            Assert.Equal(KeybindResult.Ok, result);
            Assert.Null(error);
        }

        [Theory]
        [InlineData("CTRL+CTRL+V", "invalid chord: modifier 'CTRL' repeated")]
        [InlineData("SHIFT+CTRL+V", "invalid chord: expected order CTRL+ALT+SHIFT+KEY")]
        [InlineData("WIN+V", "invalid chord: unknown modifier 'WIN'")]
        [InlineData("ctrl+V", "invalid chord: unknown modifier 'ctrl'")]
        [InlineData("CTRL+", "invalid chord: a key is required after the modifiers")]
        [InlineData("CTRL", "invalid chord: a key is required after the modifiers")]
        [InlineData("FOO", "invalid chord: unknown key 'FOO'")]
        [InlineData("CTRL+FOO", "invalid chord: unknown key 'FOO'")]
        [InlineData("v", "invalid chord: unknown key 'v' (key names are uppercase; SHIFT+V is a chord)")]
        public void ReportsTheDesignErrorText(string chord, string expected)
        {
            KeybindResult result = ChordValidator.Validate(chord, "F10", out string? error);
            Assert.Equal(KeybindResult.InvalidChord, result);
            Assert.Equal(expected, error);
        }

        [Fact]
        public void RejectsChordsLongerThan48Bytes()
        {
            string tooLong = "CTRL+" + new string('W', 44);
            KeybindResult result = ChordValidator.Validate(tooLong, "F10", out string? error);
            Assert.Equal(KeybindResult.InvalidChord, result);
            Assert.Equal("invalid chord: too long (max 48 bytes)", error);
        }

        [Fact]
        public void MarksTheConfiguredToggleChordReserved()
        {
            KeybindResult result = ChordValidator.Validate("F10", "F10", out string? error);
            Assert.Equal(KeybindResult.Reserved, result);
            Assert.Equal("reserved: 'F10' is the menu toggle", error);

            KeybindResult custom = ChordValidator.Validate("F10", "F9", out string? customError);
            Assert.Equal(KeybindResult.Ok, custom);
            Assert.Null(customError);

            KeybindResult reservedCustom = ChordValidator.Validate("CTRL+M", "CTRL+M", out string? reservedError);
            Assert.Equal(KeybindResult.Reserved, reservedCustom);
            Assert.Equal("reserved: 'CTRL+M' is the menu toggle", reservedError);
        }
    }
}
