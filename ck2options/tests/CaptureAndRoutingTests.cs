using System.Text.Json;
using CK2Options.Keybindings;
using Ck2Net.Api;
using Xunit;

namespace CK2Options.Tests
{
    public sealed class CaptureAndRoutingTests
    {
        private static readonly JsonSerializerOptions HostLike = new(JsonSerializerDefaults.Web);

        [Fact]
        public void ParsesThePageCaptureRequest()
        {
            Assert.True(KeybindMessages.TryParseCaptureRequest("{\"actionId\":\"mapmode_realms.shortcut\"}", out string actionId));
            Assert.Equal("mapmode_realms.shortcut", actionId);
        }

        [Theory]
        [InlineData((string?)null)]
        [InlineData("")]
        [InlineData("null")]
        [InlineData("{}")]
        [InlineData("[]")]
        [InlineData("{\"actionId\":\"\"}")]
        [InlineData("{\"actionId\":5}")]
        [InlineData("{\"actionId\":\"x\"")]
        public void IgnoresMalformedCaptureRequests(string? json)
        {
            Assert.False(KeybindMessages.TryParseCaptureRequest(json, out string actionId));
            Assert.Equal("", actionId);
        }

        [Fact]
        public void CaptureChosenBecomesCapturedWithTheChord()
        {
            CaptureReplyDto reply = KeybindMessages.CaptureReply("a.id", "CTRL+SHIFT+W", KeybindCaptureResult.Chosen, null);
            Assert.Equal("a.id", reply.ActionId);
            Assert.Equal("captured", reply.Status);
            Assert.Equal("CTRL+SHIFT+W", reply.Chord);
            Assert.Null(reply.Error);

            string json = JsonSerializer.Serialize(reply, HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            Assert.Equal("captured", document.RootElement.GetProperty("status").GetString());
            Assert.Equal("CTRL+SHIFT+W", document.RootElement.GetProperty("chord").GetString());
            Assert.False(document.RootElement.TryGetProperty("error", out JsonElement _));
        }

        [Fact]
        public void CaptureCancelledBecomesCancelledWithoutChordOrError()
        {
            CaptureReplyDto reply = KeybindMessages.CaptureReply("a.id", "", KeybindCaptureResult.Cancelled, null);
            Assert.Equal("cancelled", reply.Status);
            Assert.Null(reply.Chord);
            Assert.Null(reply.Error);
            string json = JsonSerializer.Serialize(reply, HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            Assert.False(document.RootElement.TryGetProperty("chord", out JsonElement _));
            Assert.False(document.RootElement.TryGetProperty("error", out JsonElement _));
        }

        [Fact]
        public void CaptureInvalidOrFailureBecomesInvalidWithAnError()
        {
            CaptureReplyDto invalid = KeybindMessages.CaptureReply("a.id", "", KeybindCaptureResult.Invalid, null);
            Assert.Equal("invalid", invalid.Status);
            Assert.Equal("invalid chord", invalid.Error);

            CaptureReplyDto native = KeybindMessages.CaptureReply("a.id", "", KeybindCaptureResult.Invalid, "invalid chord: the Windows key cannot be used");
            Assert.Equal("invalid chord: the Windows key cannot be used", native.Error);

            CaptureReplyDto busy = KeybindMessages.CaptureFailure("a.id", "capture is already in progress");
            Assert.Equal("invalid", busy.Status);
            Assert.Equal("capture is already in progress", busy.Error);

            CaptureReplyDto empty = KeybindMessages.CaptureFailure("a.id", "   ");
            Assert.Equal("capture could not start", empty.Error);
        }

        [Fact]
        public void CaptureStartErrorsPreferTheNativeText()
        {
            Assert.Equal("CK2KEYBIND is not available", KeybindMessages.CaptureStartError(KeybindResult.Unavailable, null));
            Assert.Equal("capture is already in progress", KeybindMessages.CaptureStartError(KeybindResult.CaptureBusy, null));
            Assert.Equal("unknown action", KeybindMessages.CaptureStartError(KeybindResult.NotFound, null));
            Assert.Equal("the keybindings menu is not open", KeybindMessages.CaptureStartError(KeybindResult.NotAllowed, null));
            Assert.Equal("native text", KeybindMessages.CaptureStartError(KeybindResult.NotFound, "native text"));
        }

        [Fact]
        public void BootstrapAndCaptureMessageTypesMatchThePage()
        {
            Assert.Equal("keybind-bootstrap", KeybindMessages.BootstrapType);
            Assert.Equal("keybind-capture", KeybindMessages.CaptureType);
            Assert.Equal("keybind-refresh", KeybindMessages.RefreshType);
            Assert.Equal("begin-capture", KeybindMessages.BeginCaptureType);
            Assert.Equal("cancel-capture", KeybindMessages.CancelCaptureType);

            string json = JsonSerializer.Serialize(KeybindMessages.BootstrapPayload(), HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            Assert.Equal(1, document.RootElement.GetProperty("version").GetInt32());
        }
    }
}
