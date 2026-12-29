using System;
using System.Collections.Generic;
using Ck2Net.Api;

namespace CK2Options.Keybindings
{
    /// <summary>Pure builders for the route response shapes (design sections 8.1-8.4).</summary>
    public static class KeybindResponses
    {
        public static string KindText(KeybindKind kind) => kind switch
        {
            KeybindKind.Gui => "gui",
            KeybindKind.EngineHold => "engine_hold",
            KeybindKind.EngineTap => "engine_tap",
            KeybindKind.Mod => "mod",
            _ => "gui",
        };

        public static ActionDto ToAction(KeybindAction action, LabelOverlay? labels, bool compact)
        {
            LabelOverlay overlay = labels ?? LabelOverlay.Empty;
            overlay.Resolve(action.Id, action.Label ?? string.Empty, out string label, out string description);
            string group = action.Group ?? string.Empty;
            return new ActionDto
            {
                Id = action.Id,
                Group = group,
                Groups = group.Length > 0 ? new[] { group } : Array.Empty<string>(),
                Label = label,
                Description = description,
                Kind = KindText(action.Kind),
                Source = action.Source ?? string.Empty,
                Property = action.Property ?? string.Empty,
                DefaultChord = action.DefaultChord ?? string.Empty,
                CurrentChord = action.CurrentChord ?? string.Empty,
                IsOverride = action.IsOverride,
                Divergent = action.Divergent,
                DeclarationCount = action.DeclarationCount,
                Declarations = compact ? null : Array.Empty<object>(),
            };
        }

        /// <summary>Groups all actions by equal non-empty current chord, in first-seen order.</summary>
        public static IReadOnlyList<ConflictDto> ComputeConflicts(IReadOnlyList<KeybindAction> actions)
        {
            var order = new List<string>();
            var byChord = new Dictionary<string, List<string>>(StringComparer.Ordinal);
            foreach (KeybindAction action in actions)
            {
                string chord = action.CurrentChord ?? string.Empty;
                if (chord.Length == 0)
                    continue;
                if (!byChord.TryGetValue(chord, out List<string>? ids))
                {
                    ids = new List<string>();
                    byChord[chord] = ids;
                    order.Add(chord);
                }
                ids.Add(action.Id);
            }
            var conflicts = new List<ConflictDto>();
            foreach (string chord in order)
            {
                List<string> ids = byChord[chord];
                if (ids.Count > 1)
                    conflicts.Add(new ConflictDto { Chord = chord, ActionIds = ids.ToArray() });
            }
            return conflicts;
        }

        public static ActionDto[] ToActions(IReadOnlyList<KeybindAction> actions, LabelOverlay? labels, bool compact)
        {
            var result = new ActionDto[actions.Count];
            for (int index = 0; index < actions.Count; index += 1)
                result[index] = ToAction(actions[index], labels, compact);
            return result;
        }

        public static ActionsResponse BuildActions(
            bool menuOpen,
            string? toggle,
            IReadOnlyList<KeybindAction> actions,
            LabelOverlay? labels,
            bool compact)
        {
            return new ActionsResponse
            {
                Version = 1,
                Available = true,
                LastError = null,
                MenuOpen = menuOpen,
                Toggle = toggle ?? string.Empty,
                Actions = ToActions(actions, labels, compact),
                Conflicts = ComputeConflicts(actions),
            };
        }

        public static ActionReply BuildActionReply(
            IReadOnlyList<KeybindAction> actions,
            string actionId,
            LabelOverlay? labels,
            bool compact)
        {
            KeybindAction? match = null;
            foreach (KeybindAction action in actions)
            {
                if (string.Equals(action.Id, actionId, StringComparison.Ordinal))
                {
                    match = action;
                    break;
                }
            }
            return new ActionReply
            {
                Action = match is null ? null : ToAction(match, labels, compact),
                Conflicts = ComputeConflicts(actions),
            };
        }

        public static ActionsReply BuildActionsReply(IReadOnlyList<KeybindAction> actions, LabelOverlay? labels, bool compact)
        {
            return new ActionsReply
            {
                Actions = ToActions(actions, labels, compact),
                Conflicts = ComputeConflicts(actions),
            };
        }

        public static StatusResponse BuildStatus(
            bool available,
            string? lastError,
            bool menuOpen,
            string? toggle,
            int actionCount,
            int presetCount)
        {
            return new StatusResponse
            {
                Version = 1,
                Available = available,
                LastError = lastError,
                MenuOpen = menuOpen,
                Toggle = toggle ?? string.Empty,
                ActionCount = actionCount,
                PresetCount = presetCount,
            };
        }

        public static PresetDto ToPreset(PresetDefinition preset)
        {
            var bindings = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (KeyValuePair<string, string> pair in preset.Bindings)
                bindings[pair.Key] = pair.Value;
            return new PresetDto
            {
                Id = preset.Id,
                Name = preset.Name,
                Description = preset.Description,
                Bindings = bindings,
            };
        }

        public static PresetsResponse BuildPresets(IReadOnlyList<PresetDefinition> presets)
        {
            var result = new PresetDto[presets.Count];
            for (int index = 0; index < presets.Count; index += 1)
                result[index] = ToPreset(presets[index]);
            return new PresetsResponse { Presets = result };
        }

        public static LabelsResponse BuildLabels(LabelOverlay overlay)
        {
            var labels = new Dictionary<string, object>(StringComparer.Ordinal);
            foreach (KeyValuePair<string, object> pair in overlay.Labels)
                labels[pair.Key] = pair.Value;
            var groups = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (KeyValuePair<string, string> pair in overlay.Groups)
                groups[pair.Key] = pair.Value;
            return new LabelsResponse { Labels = labels, Groups = groups };
        }
    }
}
