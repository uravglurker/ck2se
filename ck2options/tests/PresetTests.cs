using System;
using System.Collections.Generic;
using System.IO;
using CK2Options.Keybindings;
using Ck2Net.Api;
using Xunit;

namespace CK2Options.Tests
{
    public sealed class PresetTests
    {
        private static KeybindAction Action(string id, string defaultChord, string currentChord = "", bool isOverride = false, KeybindKind kind = KeybindKind.Gui)
        {
            string current = currentChord.Length == 0 && !isOverride ? defaultChord : currentChord;
            return new KeybindAction(id, "group", "Label " + id, kind, "vanilla", "shortcut", defaultChord, current, isOverride, false, 0);
        }

        [Fact]
        public void ParsesAPresetAndKeepsBindingOrder()
        {
            const string json = """
            {
              "version": 1,
              "id": "ck3-wasd",
              "name": "CK3 style WASD",
              "description": "Camera on WASD.",
              "bindings": {
                "engine.camera.up": "W",
                "mapmode_realms.shortcut": "",
                "engine.camera.down": "CTRL+ALT+S"
              }
            }
            """;
            bool parsed = PresetCatalog.TryParse(json, "F10", out PresetDefinition? preset, out string error);
            Assert.True(parsed, error);
            Assert.NotNull(preset);
            Assert.Equal("ck3-wasd", preset!.Id);
            Assert.Equal("CK3 style WASD", preset.Name);
            Assert.Equal("Camera on WASD.", preset.Description);
            Assert.Equal(new[] { "engine.camera.up", "mapmode_realms.shortcut", "engine.camera.down" }, new List<string>(preset.Bindings.Keys));
            Assert.Equal("W", preset.Bindings["engine.camera.up"]);
            Assert.Equal("", preset.Bindings["mapmode_realms.shortcut"]);
        }

        [Theory]
        [InlineData("", "the file is empty")]
        [InlineData("{", "malformed JSON")]
        [InlineData("[]", "top level must be an object")]
        [InlineData("{\"version\":2,\"id\":\"x\",\"name\":\"X\",\"bindings\":{}}", "version must be 1")]
        [InlineData("{\"version\":1,\"name\":\"X\",\"bindings\":{}}", "id is required")]
        [InlineData("{\"version\":1,\"id\":\"bad id\",\"name\":\"X\",\"bindings\":{}}", "invalid characters")]
        [InlineData("{\"version\":1,\"id\":\"x\",\"name\":\" \",\"bindings\":{}}", "name is required")]
        [InlineData("{\"version\":1,\"id\":\"x\",\"name\":\"X\",\"description\":5,\"bindings\":{}}", "description must be a string")]
        [InlineData("{\"version\":1,\"id\":\"x\",\"name\":\"X\",\"bindings\":[]}", "bindings must be an object")]
        [InlineData("{\"version\":1,\"id\":\"x\",\"name\":\"X\",\"bindings\":{\"a.b\":5}}", "binding 'a.b' must be a string chord")]
        [InlineData("{\"version\":1,\"id\":\"x\",\"name\":\"X\",\"bindings\":{\"bad id\":\"W\"}}", "unknown action 'bad id'")]
        [InlineData("{\"version\":1,\"id\":\"x\",\"name\":\"X\",\"bindings\":{\"a.b\":\"SHIFT+CTRL+V\"}}", "binding 'a.b' = 'SHIFT+CTRL+V': invalid chord: expected order CTRL+ALT+SHIFT+KEY")]
        [InlineData("{\"version\":1,\"id\":\"x\",\"name\":\"X\",\"bindings\":{\"a.b\":\"F10\"}}", "binding 'a.b' = 'F10': reserved: 'F10' is the menu toggle")]
        public void RejectsInvalidPresetFiles(string json, string expectedError)
        {
            bool parsed = PresetCatalog.TryParse(json, "F10", out PresetDefinition? preset, out string error);
            Assert.False(parsed);
            Assert.Null(preset);
            Assert.Contains(expectedError, error, StringComparison.Ordinal);
        }

        [Fact]
        public void AllowsAnEmptyBindingsObject()
        {
            const string json = "{\"version\":1,\"id\":\"traditional\",\"name\":\"Traditional CK2\",\"description\":\"Defaults.\",\"bindings\":{}}";
            Assert.True(PresetCatalog.TryParse(json, "F10", out PresetDefinition? preset, out string error), error);
            Assert.Empty(preset!.Bindings);
        }

        [Fact]
        public void BuildSkipsInvalidDuplicateAndUnknownActionPresetsWithOneLogLineEach()
        {
            var files = new[]
            {
                ("a.json", "{\"version\":1,\"id\":\"one\",\"name\":\"One\",\"bindings\":{\"engine.camera.up\":\"W\"}}"),
                ("labels.json", "{\"version\":1,\"labels\":{}}"),
                ("b.json", "{\"version\":1,\"id\":\"one\",\"name\":\"Duplicate\",\"bindings\":{}}"),
                ("c.json", "{\"version\":1,\"id\":\"two\",\"name\":\"Two\",\"bindings\":{\"missing.action\":\"Q\"}}"),
                ("d.json", "{\"version\":1,\"id\":\"three\",\"name\":\"Three\",\"bindings\":{\"engine.camera.up\":\"A\"}}"),
            };
            var logs = new List<string>();
            var known = new HashSet<string>(StringComparer.Ordinal) { "engine.camera.up" };
            IReadOnlyList<PresetDefinition> presets = PresetCatalog.Build(files, known, "F10", logs.Add);
            Assert.Equal(2, presets.Count);
            Assert.Equal("one", presets[0].Id);
            Assert.Equal("three", presets[1].Id);
            Assert.Equal(2, logs.Count);
            Assert.Contains("duplicate preset id", logs[0], StringComparison.Ordinal);
            Assert.Contains("unknown action 'missing.action'", logs[1], StringComparison.Ordinal);
        }

        [Fact]
        public void BuildKeepsUnknownActionIdsWhenTheActionTableIsUnavailable()
        {
            var files = new[]
            {
                ("a.json", "{\"version\":1,\"id\":\"one\",\"name\":\"One\",\"bindings\":{\"missing.action\":\"Q\"}}"),
            };
            IReadOnlyList<PresetDefinition> presets = PresetCatalog.Build(files, null, "F10", null);
            Assert.Single(presets);
            Assert.Equal("Q", presets[0].Bindings["missing.action"]);
        }

        [Fact]
        public void PresetApplyValidatesIdsBeforeChords()
        {
            var actions = new[] { Action("engine.camera.up", "W"), Action("engine.camera.down", "S") };
            var preset = new PresetDefinition("p", "P", "", new Dictionary<string, string>
            {
                ["engine.camera.up"] = "SHIFT+CTRL+W",
                ["missing.action"] = "Q",
            });
            bool valid = PresetApply.Validate(preset, actions, "F10", out string error);
            Assert.False(valid);
            Assert.Equal("unknown action 'missing.action'", error);
        }

        [Fact]
        public void PresetApplyReportsTheBindingIdAndChordError()
        {
            var actions = new[] { Action("engine.camera.up", "W") };
            var preset = new PresetDefinition("p", "P", "", new Dictionary<string, string>
            {
                ["engine.camera.up"] = "F10",
            });
            bool valid = PresetApply.Validate(preset, actions, "F10", out string error);
            Assert.False(valid);
            Assert.Equal("binding 'engine.camera.up': reserved: 'F10' is the menu toggle", error);

            var good = new PresetDefinition("p", "P", "", new Dictionary<string, string>
            {
                ["engine.camera.up"] = "",
            });
            Assert.True(PresetApply.Validate(good, actions, "F10", out string goodError));
            Assert.Equal("", goodError);
        }

        [Theory]
        [InlineData("mapmode_realms.shortcut", true)]
        [InlineData("ck2options_open_panel", true)]
        [InlineData("A.B_c9", true)]
        [InlineData("", false)]
        [InlineData("has space", false)]
        [InlineData("slash/id", false)]
        [InlineData("ck3-wasd", false)]
        public void ActionIdsUseTheRouteGrammar(string id, bool expected)
        {
            Assert.Equal(expected, RouteIds.IsValidActionId(id));
        }

        [Theory]
        [InlineData("ck3-wasd", true)]
        [InlineData("traditional", true)]
        [InlineData("custom_preset", true)]
        [InlineData("a b", false)]
        [InlineData("a/b", false)]
        [InlineData("", false)]
        public void PresetIdsUseTheRouteGrammar(string id, bool expected)
        {
            Assert.Equal(expected, RouteIds.IsValidPresetId(id));
        }

        [Fact]
        public void LoadsPresetsAndLabelsFromDirectories()
        {
            string root = Path.Combine(Path.GetTempPath(), "ck2options-tests-" + Guid.NewGuid().ToString("N"));
            string presetsDir = Path.Combine(root, "presets");
            Directory.CreateDirectory(presetsDir);
            try
            {
                File.WriteAllText(Path.Combine(presetsDir, "beta.json"),
                    "{\"version\":1,\"id\":\"beta\",\"name\":\"Beta\",\"bindings\":{\"engine.camera.up\":\"W\"}}");
                File.WriteAllText(Path.Combine(presetsDir, "alpha.json"),
                    "{\"version\":1,\"id\":\"alpha\",\"name\":\"Alpha\",\"bindings\":{}}");
                File.WriteAllText(Path.Combine(presetsDir, "labels.json"),
                    "{\"version\":1,\"labels\":{\"engine.camera.up\":{\"label\":\"Up\",\"description\":\"Pan up\"}},\"groups\":{\"Engine\":\"Camera\"}}");
                var logs = new List<string>();
                IReadOnlyList<PresetDefinition> presets = PresetFiles.LoadPresets(
                    new[] { presetsDir }, new HashSet<string>(StringComparer.Ordinal) { "engine.camera.up" }, "F10", logs.Add);
                Assert.Equal(new[] { "alpha", "beta" }, new[] { presets[0].Id, presets[1].Id });
                Assert.Empty(logs);

                LabelOverlay overlay = PresetFiles.LoadLabels(new[] { presetsDir }, logs.Add);
                overlay.Resolve("engine.camera.up", "Fallback", out string label, out string description);
                Assert.Equal("Up", label);
                Assert.Equal("Pan up", description);
                Assert.Equal("Camera", overlay.Groups["Engine"]);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        }

        [Fact]
        public void MissingLabelsOverlayLogsOneLineAndFallsBack()
        {
            string missing = Path.Combine(Path.GetTempPath(), "ck2options-tests-missing-" + Guid.NewGuid().ToString("N"));
            var logs = new List<string>();
            LabelOverlay overlay = PresetFiles.LoadLabels(new[] { missing }, logs.Add);
            Assert.Single(logs);
            overlay.Resolve("engine.camera.up", "Camera up", out string label, out string description);
            Assert.Equal("Camera up", label);
            Assert.Equal("", description);
        }

        [Fact]
        public void ShippedPresetsAndLabelsParse()
        {
            string? directory = FindPresetsDirectory();
            Assert.NotNull(directory);
            foreach (string name in new[] { "traditional.json", "ck3-wasd.json" })
            {
                string json = File.ReadAllText(Path.Combine(directory!, name));
                Assert.True(PresetCatalog.TryParse(json, "F10", out PresetDefinition? preset, out string error), name + ": " + error);
                Assert.NotNull(preset);
            }
            string labelsJson = File.ReadAllText(Path.Combine(directory!, "labels.json"));
            Assert.True(LabelOverlay.TryParse(labelsJson, out LabelOverlay overlay, out string labelsError), labelsError);
            overlay.Resolve("mapmode_realms.shortcut", "fallback", out string label, out string description);
            Assert.Equal("Map mode: Realms", label);
            Assert.Equal("Show realms on the map.", description);
            Assert.Equal("Map modes", overlay.Groups["main > minimap > mapmodes"]);
        }

        private static string? FindPresetsDirectory()
        {
            string? current = AppContext.BaseDirectory;
            for (int depth = 0; depth < 10 && current is not null; depth += 1)
            {
                string candidate = Path.Combine(current, "presets");
                if (File.Exists(Path.Combine(candidate, "labels.json")))
                    return candidate;
                current = Path.GetDirectoryName(current);
            }
            return null;
        }
    }
}
