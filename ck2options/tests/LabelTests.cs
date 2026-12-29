using System.Collections.Generic;
using System.Text.Json;
using CK2Options.Keybindings;
using Xunit;

namespace CK2Options.Tests
{
    public sealed class LabelTests
    {
        [Fact]
        public void ParsesStringAndObjectEntriesAndGroups()
        {
            const string json = """
            {
              "version": 1,
              "labels": {
                "engine.camera.up": "Pan camera up",
                "mapmode_realms.shortcut": {"label": "Realms", "description": "Open realms"}
              },
              "groups": {"main > minimap > mapmodes": "Minimap map modes"}
            }
            """;
            Assert.True(LabelOverlay.TryParse(json, out LabelOverlay overlay, out string error), error);
            Assert.Equal("Pan camera up", overlay.Labels["engine.camera.up"]);
            var entry = Assert.IsType<LabelEntryDto>(overlay.Labels["mapmode_realms.shortcut"]);
            Assert.Equal("Realms", entry.Label);
            Assert.Equal("Open realms", entry.Description);
            Assert.Equal("Minimap map modes", overlay.Groups["main > minimap > mapmodes"]);
        }

        [Theory]
        [InlineData("{", "malformed JSON")]
        [InlineData("[]", "top level must be an object")]
        [InlineData("{\"version\":2,\"labels\":{}}", "version must be 1")]
        [InlineData("{\"version\":1}", "labels must be an object")]
        [InlineData("{\"version\":1,\"labels\":{\"a\":5}}", "must be a string or an object")]
        [InlineData("{\"version\":1,\"labels\":{\"a\":\"\"}}", "label for 'a' is empty")]
        [InlineData("{\"version\":1,\"labels\":{\"a\":{\"label\":1}}}", "non-string 'label'")]
        [InlineData("{\"version\":1,\"labels\":{\"a\":{}}}", "no label, description or group")]
        [InlineData("{\"version\":1,\"labels\":{},\"groups\":[]}", "groups must be an object")]
        [InlineData("{\"version\":1,\"labels\":{},\"groups\":{\"g\":5}}", "must be a string")]
        public void RejectsInvalidOverlays(string json, string expectedError)
        {
            Assert.False(LabelOverlay.TryParse(json, out LabelOverlay overlay, out string error));
            Assert.Same(LabelOverlay.Empty, overlay);
            Assert.Contains(expectedError, error, System.StringComparison.Ordinal);
        }

        [Fact]
        public void ResolvesLabelAndDescriptionWithDeterministicFallback()
        {
            string json = """
            {
              "version": 1,
              "labels": {
                "one": {"label": "Overlay one", "description": "Desc one"},
                "two": "Short two",
                "three": {"description": "Desc only"},
                "four": {"label": "   ", "description": "Blank label"}
              }
            }
            """;
            Assert.True(LabelOverlay.TryParse(json, out LabelOverlay overlay, out string error), error);

            overlay.Resolve("one", "Fallback one", out string label, out string description);
            Assert.Equal("Overlay one", label);
            Assert.Equal("Desc one", description);

            overlay.Resolve("two", "Fallback two", out label, out description);
            Assert.Equal("Short two", label);
            Assert.Equal("", description);

            overlay.Resolve("three", "Fallback three", out label, out description);
            Assert.Equal("Fallback three", label);
            Assert.Equal("Desc only", description);

            overlay.Resolve("four", "Fallback four", out label, out description);
            Assert.Equal("Fallback four", label);
            Assert.Equal("Blank label", description);

            overlay.Resolve("missing", "", out label, out description);
            Assert.Equal("missing", label);
            Assert.Equal("", description);

            overlay.Resolve("missing", "Table label", out label, out description);
            Assert.Equal("Table label", label);
        }

        [Fact]
        public void MergeOverridesEntriesAndKeepsTheRest()
        {
            Assert.True(LabelOverlay.TryParse(
                "{\"version\":1,\"labels\":{\"a\":\"A\",\"b\":\"B\"},\"groups\":{\"g1\":\"G1\",\"g2\":\"G2\"}}",
                out LabelOverlay first, out string error), error);
            Assert.True(LabelOverlay.TryParse(
                "{\"version\":1,\"labels\":{\"b\":\"B2\",\"c\":\"C\"},\"groups\":{\"g2\":\"G2b\"}}",
                out LabelOverlay second, out string mergeError), mergeError);
            LabelOverlay merged = LabelOverlay.Merge(first, second);
            Assert.Equal("A", merged.Labels["a"]);
            Assert.Equal("B2", merged.Labels["b"]);
            Assert.Equal("C", merged.Labels["c"]);
            Assert.Equal("G1", merged.Groups["g1"]);
            Assert.Equal("G2b", merged.Groups["g2"]);
        }

        [Fact]
        public void LabelsResponseKeepsStringAndObjectFormsUnderWebDefaults()
        {
            const string json = """
            {
              "version": 1,
              "labels": {
                "engine.camera.up": "Pan camera up",
                "mapmode_realms.shortcut": {"label": "Realms", "description": "Open realms"}
              },
              "groups": {"Engine": "Camera"}
            }
            """;
            Assert.True(LabelOverlay.TryParse(json, out LabelOverlay overlay, out string error), error);
            LabelsResponse response = KeybindResponses.BuildLabels(overlay);
            var options = new JsonSerializerOptions(JsonSerializerDefaults.Web);
            string serialized = JsonSerializer.Serialize(response, options);
            using JsonDocument document = JsonDocument.Parse(serialized);
            JsonElement root = document.RootElement;
            Assert.Equal("Pan camera up", root.GetProperty("labels").GetProperty("engine.camera.up").GetString());
            JsonElement entry = root.GetProperty("labels").GetProperty("mapmode_realms.shortcut");
            Assert.Equal("Realms", entry.GetProperty("label").GetString());
            Assert.Equal("Open realms", entry.GetProperty("description").GetString());
            Assert.False(entry.TryGetProperty("group", out JsonElement _));
            Assert.Equal("Camera", root.GetProperty("groups").GetProperty("Engine").GetString());
        }
    }
}
