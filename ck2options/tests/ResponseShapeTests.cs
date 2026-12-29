using System.Collections.Generic;
using System.Text.Json;
using CK2Options.Keybindings;
using Ck2Net.Api;
using Xunit;

namespace CK2Options.Tests
{
    public sealed class ResponseShapeTests
    {
        private static readonly JsonSerializerOptions HostLike = new(JsonSerializerDefaults.Web);

        private static KeybindAction Action(
            string id,
            string group = "multiple",
            string label = "",
            KeybindKind kind = KeybindKind.Gui,
            string source = "vanilla",
            string property = "shortcut",
            string defaultChord = "W",
            string currentChord = "W",
            bool isOverride = false,
            bool divergent = false,
            int declarationCount = 2)
        {
            return new KeybindAction(id, group, label, kind, source, property, defaultChord, currentChord, isOverride, divergent, declarationCount);
        }

        [Fact]
        public void ActionShapeFollowsTheDesignContract()
        {
            Assert.True(LabelOverlay.TryParse(
                "{\"version\":1,\"labels\":{\"mapmode_realms.shortcut\":{\"label\":\"Realms\",\"description\":\"Open realms\"}}}",
                out LabelOverlay labels, out string error), error);
            KeybindAction action = Action("mapmode_realms.shortcut", label: "Mapmode realms");
            ActionDto dto = KeybindResponses.ToAction(action, labels, compact: false);
            Assert.Equal("mapmode_realms.shortcut", dto.Id);
            Assert.Equal("multiple", dto.Group);
            Assert.Equal(new[] { "multiple" }, dto.Groups);
            Assert.Equal("Realms", dto.Label);
            Assert.Equal("Open realms", dto.Description);
            Assert.Equal("gui", dto.Kind);
            Assert.Equal("vanilla", dto.Source);
            Assert.Equal("shortcut", dto.Property);
            Assert.Equal("W", dto.DefaultChord);
            Assert.Equal("W", dto.CurrentChord);
            Assert.False(dto.IsOverride);
            Assert.False(dto.Divergent);
            Assert.Equal(2, dto.DeclarationCount);
            Assert.NotNull(dto.Declarations);
            Assert.Empty(dto.Declarations!);

            ActionDto compact = KeybindResponses.ToAction(action, labels, compact: true);
            Assert.Null(compact.Declarations);
        }

        [Theory]
        [InlineData(KeybindKind.Gui, "gui")]
        [InlineData(KeybindKind.EngineHold, "engine_hold")]
        [InlineData(KeybindKind.EngineTap, "engine_tap")]
        [InlineData(KeybindKind.Mod, "mod")]
        public void KindNamesMatchThePage(KeybindKind kind, string expected)
        {
            Assert.Equal(expected, KeybindResponses.KindText(kind));
        }

        [Fact]
        public void ActionsResponseSerializesTheContractFieldNames()
        {
            KeybindAction[] actions =
            {
                Action("mapmode_realms.shortcut", defaultChord: "W", currentChord: "W", declarationCount: 2),
                Action("engine.camera.up", group: "Engine", label: "Camera up", kind: KeybindKind.EngineHold,
                    source: "ck2keybind", property: "", defaultChord: "", currentChord: "", declarationCount: 0),
                Action("ck2options_open", group: "ck2options", label: "Open", kind: KeybindKind.Mod,
                    source: "ck2options", property: "custom", defaultChord: "CTRL+ALT+P", currentChord: "CTRL+ALT+P", declarationCount: 0),
            };
            ActionsResponse response = KeybindResponses.BuildActions(false, "F10", actions, null, compact: false);
            string json = JsonSerializer.Serialize(response, HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            JsonElement root = document.RootElement;
            Assert.Equal(1, root.GetProperty("version").GetInt32());
            Assert.True(root.GetProperty("available").GetBoolean());
            Assert.Equal(JsonValueKind.Null, root.GetProperty("lastError").ValueKind);
            Assert.False(root.GetProperty("menuOpen").GetBoolean());
            Assert.Equal("F10", root.GetProperty("toggle").GetString());
            JsonElement first = root.GetProperty("actions")[0];
            Assert.Equal("mapmode_realms.shortcut", first.GetProperty("id").GetString());
            Assert.True(first.TryGetProperty("group", out _));
            Assert.True(first.TryGetProperty("groups", out _));
            Assert.True(first.TryGetProperty("label", out _));
            Assert.True(first.TryGetProperty("description", out _));
            Assert.True(first.TryGetProperty("kind", out _));
            Assert.True(first.TryGetProperty("source", out _));
            Assert.True(first.TryGetProperty("property", out _));
            Assert.True(first.TryGetProperty("defaultChord", out _));
            Assert.True(first.TryGetProperty("currentChord", out _));
            Assert.True(first.TryGetProperty("isOverride", out _));
            Assert.True(first.TryGetProperty("divergent", out _));
            Assert.True(first.TryGetProperty("declarationCount", out _));
            Assert.Equal(JsonValueKind.Array, first.GetProperty("declarations").ValueKind);
            Assert.Equal("engine_hold", root.GetProperty("actions")[1].GetProperty("kind").GetString());
            Assert.Equal("mod", root.GetProperty("actions")[2].GetProperty("kind").GetString());
            Assert.Equal("ck2options", root.GetProperty("actions")[2].GetProperty("source").GetString());
            Assert.Equal("custom", root.GetProperty("actions")[2].GetProperty("property").GetString());
            Assert.Equal(JsonValueKind.Array, root.GetProperty("conflicts").ValueKind);
        }

        [Fact]
        public void CompactActionsOmitDeclarations()
        {
            KeybindAction[] actions = { Action("mapmode_realms.shortcut") };
            ActionsResponse response = KeybindResponses.BuildActions(true, "F10", actions, null, compact: true);
            string json = JsonSerializer.Serialize(response, HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            JsonElement action = document.RootElement.GetProperty("actions")[0];
            Assert.False(action.TryGetProperty("declarations", out JsonElement _));
            Assert.True(action.TryGetProperty("description", out _));
        }

        [Fact]
        public void ConflictsGroupAllActionsByEqualNonEmptyCurrentChordInFirstSeenOrder()
        {
            KeybindAction[] actions =
            {
                Action("a", defaultChord: "ESCAPE", currentChord: "ESCAPE"),
                Action("b", defaultChord: "ENTER", currentChord: "ENTER"),
                Action("c", defaultChord: "W", currentChord: "W"),
                Action("d", defaultChord: "ESCAPE", currentChord: "ESCAPE"),
                Action("unbound1", defaultChord: "", currentChord: "", isOverride: true),
                Action("unbound2", defaultChord: "", currentChord: "", isOverride: true),
                Action("e", defaultChord: "W", currentChord: "CTRL+W", isOverride: true),
                Action("f", defaultChord: "Q", currentChord: "ENTER", isOverride: true),
            };
            IReadOnlyList<ConflictDto> conflicts = KeybindResponses.ComputeConflicts(actions);
            Assert.Equal(2, conflicts.Count);
            Assert.Equal("ESCAPE", conflicts[0].Chord);
            Assert.Equal(new[] { "a", "d" }, conflicts[0].ActionIds);
            Assert.Equal("ENTER", conflicts[1].Chord);
            Assert.Equal(new[] { "b", "f" }, conflicts[1].ActionIds);

            string json = JsonSerializer.Serialize(KeybindResponses.BuildActions(true, "F10", actions, null, true), HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            Assert.Equal(2, document.RootElement.GetProperty("conflicts").GetArrayLength());
        }

        [Fact]
        public void ActionAndActionsRepliesCarryTheUpdatedActionAndConflicts()
        {
            KeybindAction[] actions =
            {
                Action("mapmode_realms.shortcut", defaultChord: "W", currentChord: "Y", isOverride: true),
                Action("other.shortcut", defaultChord: "Y", currentChord: "Y"),
            };
            ActionReply reply = KeybindResponses.BuildActionReply(actions, "mapmode_realms.shortcut", null, false);
            Assert.NotNull(reply.Action);
            Assert.Equal("Y", reply.Action!.CurrentChord);
            Assert.True(reply.Action.IsOverride);
            Assert.Single(reply.Conflicts);
            Assert.Equal(new[] { "mapmode_realms.shortcut", "other.shortcut" }, reply.Conflicts[0].ActionIds);

            ActionReply missing = KeybindResponses.BuildActionReply(actions, "nope", null, false);
            Assert.Null(missing.Action);

            ActionsReply all = KeybindResponses.BuildActionsReply(actions, null, false);
            Assert.Equal(2, all.Actions.Count);
            Assert.Single(all.Conflicts);
        }

        [Fact]
        public void StatusShapeMatchesTheDesign()
        {
            StatusResponse status = KeybindResponses.BuildStatus(false, "CK2KEYBIND is not available", false, "", 0, 3);
            string json = JsonSerializer.Serialize(status, HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            JsonElement root = document.RootElement;
            Assert.Equal(1, root.GetProperty("version").GetInt32());
            Assert.False(root.GetProperty("available").GetBoolean());
            Assert.Equal("CK2KEYBIND is not available", root.GetProperty("lastError").GetString());
            Assert.False(root.GetProperty("menuOpen").GetBoolean());
            Assert.Equal("", root.GetProperty("toggle").GetString());
            Assert.Equal(0, root.GetProperty("actionCount").GetInt32());
            Assert.Equal(3, root.GetProperty("presetCount").GetInt32());
        }

        [Fact]
        public void PresetsResponseKeepsActionIdsAndOrder()
        {
            var preset = new PresetDefinition("ck3-wasd", "CK3 style WASD", "Camera on WASD.",
                new Dictionary<string, string>
                {
                    ["engine.camera.up"] = "W",
                    ["mapmode_realms.shortcut"] = "",
                });
            PresetsResponse response = KeybindResponses.BuildPresets(new[] { preset });
            string json = JsonSerializer.Serialize(response, HostLike);
            using JsonDocument document = JsonDocument.Parse(json);
            JsonElement item = document.RootElement.GetProperty("presets")[0];
            Assert.Equal("ck3-wasd", item.GetProperty("id").GetString());
            Assert.Equal("CK3 style WASD", item.GetProperty("name").GetString());
            Assert.Equal("Camera on WASD.", item.GetProperty("description").GetString());
            JsonElement bindings = item.GetProperty("bindings");
            Assert.Equal("W", bindings.GetProperty("engine.camera.up").GetString());
            Assert.Equal("", bindings.GetProperty("mapmode_realms.shortcut").GetString());
            int bindingCount = 0;
            foreach (JsonProperty ignored in bindings.EnumerateObject())
                bindingCount += 1;
            Assert.Equal(2, bindingCount);
        }

        [Theory]
        [InlineData(KeybindResult.InvalidChord, 400, "invalid chord")]
        [InlineData(KeybindResult.NotFound, 404, "unknown action 'x'")]
        [InlineData(KeybindResult.Reserved, 409, "reserved chord")]
        [InlineData(KeybindResult.CaptureBusy, 409, "capture is already in progress")]
        [InlineData(KeybindResult.Unavailable, 503, "CK2KEYBIND is not available")]
        [InlineData(KeybindResult.Duplicate, 409, "duplicate keybind")]
        [InlineData(KeybindResult.NotAllowed, 400, "the keybind change is not allowed")]
        [InlineData(KeybindResult.Full, 409, "the keybind table is full")]
        [InlineData(KeybindResult.Error, 500, "the keybind change failed")]
        public void KeybindResultsMapToRouteStatusCodes(KeybindResult result, int status, string expectedError)
        {
            HttpResult response = KeybindErrors.FromResult(result, null, "x");
            Assert.Equal(status, response.StatusCode);
            var body = Assert.IsType<HttpError>(response.Body);
            Assert.Equal(status, body.Status);
            Assert.Equal(expectedError, body.Error);
        }

        [Fact]
        public void ResultMappingPrefersTheNativeErrorText()
        {
            HttpResult response = KeybindErrors.FromResult(KeybindResult.Reserved, "reserved: 'F10' is the menu toggle", "x");
            Assert.Equal(409, response.StatusCode);
            var body = Assert.IsType<HttpError>(response.Body);
            Assert.Equal("reserved: 'F10' is the menu toggle", body.Error);
        }
    }
}
