using System;
using System.Collections.Generic;
using System.Text.Json;

namespace CK2Options.Keybindings
{
    /// <summary>Labels overlay from presets/labels.json: per-action label/description entries plus group headings.</summary>
    public sealed class LabelOverlay
    {
        public static readonly LabelOverlay Empty = new(
            new Dictionary<string, object>(StringComparer.Ordinal),
            new Dictionary<string, string>(StringComparer.Ordinal));

        /// <summary>Values are either a non-empty string label or a <see cref="LabelEntryDto"/>.</summary>
        public IReadOnlyDictionary<string, object> Labels { get; }

        public IReadOnlyDictionary<string, string> Groups { get; }

        private LabelOverlay(Dictionary<string, object> labels, Dictionary<string, string> groups)
        {
            Labels = labels;
            Groups = groups;
        }

        public static bool TryParse(string json, out LabelOverlay overlay, out string error)
        {
            overlay = Empty;
            error = string.Empty;
            if (string.IsNullOrWhiteSpace(json))
            {
                error = "the overlay is empty";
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
                if (!root.TryGetProperty("labels", out JsonElement labelsElement) ||
                    labelsElement.ValueKind != JsonValueKind.Object)
                {
                    error = "labels must be an object";
                    return false;
                }
                var labels = new Dictionary<string, object>(StringComparer.Ordinal);
                foreach (JsonProperty property in labelsElement.EnumerateObject())
                {
                    if (property.Value.ValueKind == JsonValueKind.String)
                    {
                        string text = property.Value.GetString() ?? string.Empty;
                        if (text.Trim().Length == 0)
                        {
                            error = $"label for '{property.Name}' is empty";
                            return false;
                        }
                        labels[property.Name] = text;
                        continue;
                    }
                    if (property.Value.ValueKind != JsonValueKind.Object)
                    {
                        error = $"label for '{property.Name}' must be a string or an object";
                        return false;
                    }
                    var entry = new LabelEntryDto();
                    bool anyField = false;
                    foreach (JsonProperty field in property.Value.EnumerateObject())
                    {
                        if (field.Value.ValueKind != JsonValueKind.String)
                        {
                            error = $"label for '{property.Name}' has a non-string '{field.Name}'";
                            return false;
                        }
                        string value = field.Value.GetString() ?? string.Empty;
                        switch (field.Name)
                        {
                            case "label":
                                entry.Label = value;
                                anyField = true;
                                break;
                            case "description":
                                entry.Description = value;
                                anyField = true;
                                break;
                            case "group":
                                entry.Group = value;
                                anyField = true;
                                break;
                        }
                    }
                    if (!anyField)
                    {
                        error = $"label for '{property.Name}' has no label, description or group";
                        return false;
                    }
                    labels[property.Name] = entry;
                }

                var groups = new Dictionary<string, string>(StringComparer.Ordinal);
                if (root.TryGetProperty("groups", out JsonElement groupsElement))
                {
                    if (groupsElement.ValueKind != JsonValueKind.Object)
                    {
                        error = "groups must be an object";
                        return false;
                    }
                    foreach (JsonProperty property in groupsElement.EnumerateObject())
                    {
                        if (property.Value.ValueKind != JsonValueKind.String)
                        {
                            error = $"group heading for '{property.Name}' must be a string";
                            return false;
                        }
                        groups[property.Name] = property.Value.GetString() ?? string.Empty;
                    }
                }

                overlay = new LabelOverlay(labels, groups);
                return true;
            }
        }

        /// <summary>Later entries replace earlier ones for the same key; other entries are kept.</summary>
        public static LabelOverlay Merge(LabelOverlay first, LabelOverlay second)
        {
            var labels = new Dictionary<string, object>(first.Labels, StringComparer.Ordinal);
            foreach (KeyValuePair<string, object> pair in second.Labels)
                labels[pair.Key] = pair.Value;
            var groups = new Dictionary<string, string>(first.Groups, StringComparer.Ordinal);
            foreach (KeyValuePair<string, string> pair in second.Groups)
                groups[pair.Key] = pair.Value;
            return new LabelOverlay(labels, groups);
        }

        /// <summary>Label resolution: overlay label, then the action's own label, then the id.</summary>
        public void Resolve(string actionId, string fallbackLabel, out string label, out string description)
        {
            description = string.Empty;
            if (Labels.TryGetValue(actionId, out object? raw))
            {
                if (raw is string text)
                {
                    if (text.Trim().Length > 0)
                    {
                        label = text;
                        return;
                    }
                }
                else if (raw is LabelEntryDto entry)
                {
                    description = entry.Description ?? string.Empty;
                    if (entry.Label is not null && entry.Label.Trim().Length > 0)
                    {
                        label = entry.Label;
                        return;
                    }
                }
            }
            label = fallbackLabel is not null && fallbackLabel.Trim().Length > 0 ? fallbackLabel : actionId;
        }
    }
}
