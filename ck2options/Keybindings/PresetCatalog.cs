using System;
using System.Collections.Generic;
using System.Text.Json;
using Ck2Net.Api;

namespace CK2Options.Keybindings
{
    /// <summary>One validated preset: id, display text and the action id -> chord bindings.</summary>
    public sealed class PresetDefinition
    {
        public PresetDefinition(string id, string name, string description, IReadOnlyDictionary<string, string> bindings)
        {
            Id = id;
            Name = name;
            Description = description;
            var copy = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (KeyValuePair<string, string> pair in bindings)
                copy[pair.Key] = pair.Value;
            Bindings = copy;
        }

        public string Id { get; }

        public string Name { get; }

        public string Description { get; }

        public IReadOnlyDictionary<string, string> Bindings { get; }
    }

    /// <summary>Preset file parsing and catalog validation; fail-closed per file, first preset id wins.</summary>
    public static class PresetCatalog
    {
        public static bool TryParse(string json, string? toggleChord, out PresetDefinition? preset, out string error)
        {
            preset = null;
            error = string.Empty;
            if (string.IsNullOrWhiteSpace(json))
            {
                error = "the file is empty";
                return false;
            }
            JsonDocument document;
            try
            {
                document = JsonDocument.Parse(json);
            }
            catch (JsonException exception)
            {
                error = "malformed JSON: " + exception.Message;
                return false;
            }
            using (document)
            {
                JsonElement root = document.RootElement;
                if (root.ValueKind != JsonValueKind.Object)
                {
                    error = "top level must be an object";
                    return false;
                }
                if (!root.TryGetProperty("version", out JsonElement version) ||
                    version.ValueKind != JsonValueKind.Number || !version.TryGetInt32(out int versionNumber) ||
                    versionNumber != 1)
                {
                    error = "version must be 1";
                    return false;
                }
                if (!root.TryGetProperty("id", out JsonElement idElement) ||
                    idElement.ValueKind != JsonValueKind.String)
                {
                    error = "id is required";
                    return false;
                }
                string id = idElement.GetString() ?? string.Empty;
                if (!RouteIds.IsValidPresetId(id))
                {
                    error = $"id '{id}' has invalid characters";
                    return false;
                }
                if (!root.TryGetProperty("name", out JsonElement nameElement) ||
                    nameElement.ValueKind != JsonValueKind.String ||
                    (nameElement.GetString() ?? string.Empty).Trim().Length == 0)
                {
                    error = "name is required";
                    return false;
                }
                string name = nameElement.GetString()!.Trim();

                string description = string.Empty;
                if (root.TryGetProperty("description", out JsonElement descriptionElement))
                {
                    if (descriptionElement.ValueKind != JsonValueKind.String)
                    {
                        error = "description must be a string";
                        return false;
                    }
                    description = descriptionElement.GetString() ?? string.Empty;
                }

                if (!root.TryGetProperty("bindings", out JsonElement bindingsElement) ||
                    bindingsElement.ValueKind != JsonValueKind.Object)
                {
                    error = "bindings must be an object";
                    return false;
                }
                var bindings = new Dictionary<string, string>(StringComparer.Ordinal);
                foreach (JsonProperty property in bindingsElement.EnumerateObject())
                {
                    if (property.Value.ValueKind != JsonValueKind.String)
                    {
                        error = $"binding '{property.Name}' must be a string chord";
                        return false;
                    }
                    if (!RouteIds.IsValidActionId(property.Name))
                    {
                        error = $"unknown action '{property.Name}'";
                        return false;
                    }
                    string chord = property.Value.GetString() ?? string.Empty;
                    KeybindResult check = ChordValidator.Validate(chord, toggleChord, out string? chordError);
                    if (check != KeybindResult.Ok)
                    {
                        error = $"binding '{property.Name}' = '{chord}': {chordError}";
                        return false;
                    }
                    bindings[property.Name] = chord;
                }

                preset = new PresetDefinition(id, name, description, bindings);
                return true;
            }
        }

        /// <summary>Validates files in the given order; invalid files, duplicate ids and ids absent from the action table are skipped with one log line.</summary>
        public static IReadOnlyList<PresetDefinition> Build(
            IEnumerable<(string FileName, string Json)> files,
            IReadOnlySet<string>? knownActionIds,
            string? toggleChord,
            Action<string>? log)
        {
            var presets = new List<PresetDefinition>();
            var seenIds = new HashSet<string>(StringComparer.Ordinal);
            foreach ((string fileName, string json) in files)
            {
                if (string.Equals(fileName, "labels.json", StringComparison.OrdinalIgnoreCase))
                    continue;
                if (!TryParse(json, toggleChord, out PresetDefinition? preset, out string error) || preset is null)
                {
                    log?.Invoke($"ck2options: preset file '{fileName}' skipped: {error}");
                    continue;
                }
                if (seenIds.Contains(preset.Id))
                {
                    log?.Invoke($"ck2options: preset '{preset.Id}' in '{fileName}' skipped: duplicate preset id");
                    continue;
                }
                if (knownActionIds is not null)
                {
                    string? unknown = null;
                    foreach (string actionId in preset.Bindings.Keys)
                    {
                        if (!knownActionIds.Contains(actionId))
                        {
                            unknown = actionId;
                            break;
                        }
                    }
                    if (unknown is not null)
                    {
                        log?.Invoke($"ck2options: preset '{preset.Id}' in '{fileName}' skipped: unknown action '{unknown}'");
                        continue;
                    }
                }
                seenIds.Add(preset.Id);
                presets.Add(preset);
            }
            return presets;
        }
    }
}
