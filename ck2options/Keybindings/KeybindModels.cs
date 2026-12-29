using System.Collections.Generic;
using System.Text.Json.Serialization;

namespace CK2Options.Keybindings
{
    /// <summary>JSON shapes of the /ck2options routes; property names are pinned so the host serializer options do not change the contract.</summary>
    public sealed class ActionDto
    {
        [JsonPropertyName("id")]
        public string Id { get; set; } = string.Empty;

        [JsonPropertyName("group")]
        public string Group { get; set; } = string.Empty;

        [JsonPropertyName("groups")]
        public string[] Groups { get; set; } = System.Array.Empty<string>();

        [JsonPropertyName("label")]
        public string Label { get; set; } = string.Empty;

        [JsonPropertyName("description")]
        public string Description { get; set; } = string.Empty;

        [JsonPropertyName("kind")]
        public string Kind { get; set; } = "gui";

        [JsonPropertyName("source")]
        public string Source { get; set; } = string.Empty;

        [JsonPropertyName("property")]
        public string Property { get; set; } = string.Empty;

        [JsonPropertyName("defaultChord")]
        public string DefaultChord { get; set; } = string.Empty;

        [JsonPropertyName("currentChord")]
        public string CurrentChord { get; set; } = string.Empty;

        [JsonPropertyName("isOverride")]
        public bool IsOverride { get; set; }

        [JsonPropertyName("divergent")]
        public bool Divergent { get; set; }

        [JsonPropertyName("declarationCount")]
        public int DeclarationCount { get; set; }

        /// <summary>Null in compact mode (the property is omitted); an empty list otherwise because the API exposes no declarations.</summary>
        [JsonPropertyName("declarations")]
        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public object[]? Declarations { get; set; }
    }

    public sealed class ConflictDto
    {
        [JsonPropertyName("chord")]
        public string Chord { get; set; } = string.Empty;

        [JsonPropertyName("actionIds")]
        public string[] ActionIds { get; set; } = System.Array.Empty<string>();
    }

    public sealed class ActionsResponse
    {
        [JsonPropertyName("version")]
        public int Version { get; set; } = 1;

        [JsonPropertyName("available")]
        public bool Available { get; set; } = true;

        [JsonPropertyName("lastError")]
        public string? LastError { get; set; }

        [JsonPropertyName("menuOpen")]
        public bool MenuOpen { get; set; }

        [JsonPropertyName("toggle")]
        public string Toggle { get; set; } = string.Empty;

        [JsonPropertyName("actions")]
        public IReadOnlyList<ActionDto> Actions { get; set; } = System.Array.Empty<ActionDto>();

        [JsonPropertyName("conflicts")]
        public IReadOnlyList<ConflictDto> Conflicts { get; set; } = System.Array.Empty<ConflictDto>();
    }

    public sealed class StatusResponse
    {
        [JsonPropertyName("version")]
        public int Version { get; set; } = 1;

        [JsonPropertyName("available")]
        public bool Available { get; set; }

        [JsonPropertyName("lastError")]
        public string? LastError { get; set; }

        [JsonPropertyName("menuOpen")]
        public bool MenuOpen { get; set; }

        [JsonPropertyName("toggle")]
        public string Toggle { get; set; } = string.Empty;

        [JsonPropertyName("actionCount")]
        public int ActionCount { get; set; }

        [JsonPropertyName("presetCount")]
        public int PresetCount { get; set; }
    }

    public sealed class ActionReply
    {
        [JsonPropertyName("action")]
        public ActionDto? Action { get; set; }

        [JsonPropertyName("conflicts")]
        public IReadOnlyList<ConflictDto> Conflicts { get; set; } = System.Array.Empty<ConflictDto>();
    }

    public sealed class ActionsReply
    {
        [JsonPropertyName("actions")]
        public IReadOnlyList<ActionDto> Actions { get; set; } = System.Array.Empty<ActionDto>();

        [JsonPropertyName("conflicts")]
        public IReadOnlyList<ConflictDto> Conflicts { get; set; } = System.Array.Empty<ConflictDto>();
    }

    public sealed class PresetDto
    {
        [JsonPropertyName("id")]
        public string Id { get; set; } = string.Empty;

        [JsonPropertyName("name")]
        public string Name { get; set; } = string.Empty;

        [JsonPropertyName("description")]
        public string Description { get; set; } = string.Empty;

        [JsonPropertyName("bindings")]
        public IReadOnlyDictionary<string, string> Bindings { get; set; } =
            new Dictionary<string, string>(System.StringComparer.Ordinal);
    }

    public sealed class PresetsResponse
    {
        [JsonPropertyName("presets")]
        public IReadOnlyList<PresetDto> Presets { get; set; } = System.Array.Empty<PresetDto>();
    }

    public sealed class LabelEntryDto
    {
        [JsonPropertyName("label")]
        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public string? Label { get; set; }

        [JsonPropertyName("description")]
        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public string? Description { get; set; }

        [JsonPropertyName("group")]
        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public string? Group { get; set; }
    }

    public sealed class LabelsResponse
    {
        [JsonPropertyName("labels")]
        public IReadOnlyDictionary<string, object> Labels { get; set; } =
            new Dictionary<string, object>(System.StringComparer.Ordinal);

        [JsonPropertyName("groups")]
        public IReadOnlyDictionary<string, string> Groups { get; set; } =
            new Dictionary<string, string>(System.StringComparer.Ordinal);
    }

    public sealed class ChordRequest
    {
        [JsonPropertyName("chord")]
        public string? Chord { get; set; }
    }

    public sealed class CaptureReplyDto
    {
        [JsonPropertyName("actionId")]
        public string ActionId { get; set; } = string.Empty;

        [JsonPropertyName("status")]
        public string Status { get; set; } = string.Empty;

        [JsonPropertyName("chord")]
        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public string? Chord { get; set; }

        [JsonPropertyName("error")]
        [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
        public string? Error { get; set; }
    }
}
