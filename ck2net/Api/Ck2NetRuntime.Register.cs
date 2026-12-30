using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api.Content;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        /// <summary>Hands one trigger to the host and answers the script key <mod id>_<name>.</summary>
        internal static string RegisterTrigger(string name, ValueKind kind, nint body, nint state)
        {
            if (!EnsureConfigure("trigger", name, state))
                return ScriptKey(name);
            Table host = Host;
            byte registered;
            fixed (byte* nameUtf8 = Utf8Z(name))
                registered = host.RegisterTrigger((nint)nameUtf8, (int)kind, body, state);
            if (registered == 0)
            {
                ReleaseState(state);
                return ScriptKey(name);
            }
            RecordBody(state, "trigger", name);
            return ScriptKey(name);
        }

        /// <summary>The effect half of RegisterTrigger: a refusal releases the state; answers <mod id>_<name>.</summary>
        internal static string RegisterEffect(string name, ValueKind kind, nint body, nint state)
        {
            if (!EnsureConfigure("effect", name, state))
                return ScriptKey(name);
            Table host = Host;
            byte registered;
            fixed (byte* nameUtf8 = Utf8Z(name))
                registered = host.RegisterEffect((nint)nameUtf8, (int)kind, body, state);
            if (registered == 0)
            {
                ReleaseState(state);
                return ScriptKey(name);
            }
            RecordBody(state, "effect", name);
            return ScriptKey(name);
        }

        /// <summary>Registers a replacement or wrapper for an existing trigger key; answers the key.</summary>
        internal static string RegisterTriggerOverride(string key, bool wrap, nint body, nint state)
        {
            if (!EnsureConfigure("override trigger", key, state))
                return key;
            Table host = Host;
            byte registered;
            fixed (byte* keyUtf8 = Utf8Z(key))
                registered = host.RegisterTriggerOverride((nint)keyUtf8, wrap ? 1 : 0, body,
                                                           state);
            if (registered == 0)
            {
                ReleaseState(state);
                return key;
            }
            RecordOverrideBody(state, wrap ? "trigger wrap" : "trigger override", key);
            return key;
        }

        /// <summary>Registers a replacement or wrapper for an existing effect key; answers the key.</summary>
        internal static string RegisterEffectOverride(string key, bool wrap, nint body, nint state)
        {
            if (!EnsureConfigure("override effect", key, state))
                return key;
            Table host = Host;
            byte registered;
            fixed (byte* keyUtf8 = Utf8Z(key))
                registered = host.RegisterEffectOverride((nint)keyUtf8, wrap ? 1 : 0, body, state);
            if (registered == 0)
            {
                ReleaseState(state);
                return key;
            }
            RecordOverrideBody(state, wrap ? "effect wrap" : "effect override", key);
            return key;
        }

        /// <summary>Registers one scripted score-value surface (mode 0 multiply, 1 add, 2 set, 3 wrap, 4 add-modifier, 5 define); answers the name.</summary>
        internal static string RegisterScoreValue(string name, int mode, nint body, nint state, string kind)
        {
            if (!EnsureConfigure(kind, name, state))
                return name;
            Table host = Host;
            byte registered;
            fixed (byte* nameUtf8 = Utf8Z(name))
                registered = host.RegisterScoreValue((nint)nameUtf8, mode, body, state);
            if (registered == 0)
            {
                ReleaseState(state);
                return name;
            }
            RecordOverrideBody(state, kind, name);
            return name;
        }

        internal static unsafe bool HasScoreValue(string name)
        {
            if (!_bound)
                return false;
            Table host = Host;
            byte present;
            fixed (byte* nameUtf8 = Utf8Z(name))
                present = host.HasScoreValue((nint)nameUtf8);
            return present != 0;
        }

        // Registration is Configure-only on the configuring thread: a thread with no mod id cannot touch
        // the registration maps or the native key table, even while another mod's Configure is running.
        private static bool EnsureConfigure(string kind, string name, nint state)
        {
            if (CurrentModId.Length != 0)
                return true;
            LogLine(LogLevelError, $"ck2net: {kind} '{name}' registered outside a mod's Configure - refused");
            ReleaseState(state);
            return false;
        }

        internal static byte CallOriginalTriggerHost() =>
            _bound ? Host.CallOriginalTrigger() : (byte)0;

        internal static void CallOriginalEffectHost()
        {
            if (_bound)
                Host.CallOriginalEffect();
        }

        private static void RecordOverrideBody(nint state, string kind, string key)
        {
            if (state == 0)
                return;
            Bodies[state] = new BodyOwner(CurrentModId, kind, key);
        }

        /// <summary>The script key a trigger or effect is filed under.</summary>
        internal static string ScriptKey(string name)
        {
            string modId = CurrentModId;
            return modId.Length == 0 ? name : $"{modId}_{name}";
        }

        /// <summary>Hands one on_action listener to the host.</summary>
        internal static void RegisterAction(string name, nint body, nint state)
        {
            if (!EnsureConfigure("action", name, state))
                return;
            Table host = Host;
            byte registered;
            fixed (byte* nameUtf8 = Utf8Z(name))
                registered = host.RegisterAction((nint)nameUtf8, body, state);
            if (registered == 0)
            {
                ReleaseState(state);
                return;
            }
            RecordBody(state, "action", name);
        }

        /// <summary>Appends one event to an on_action's own events list, after everything the parse
        /// resolved: the engine gates the entry on the event's own trigger (0x1408AD280#L23-L35),
        /// which a listener body's FireEvent skips. False when the process holds no host table or
        /// the host refused, which it logs.</summary>
        internal static unsafe bool AddActionEvent(string actionName, string eventName)
        {
            if (!_bound)
                return false;
            if (CurrentModId.Length == 0)
            {
                LogLine(LogLevelError,
                    $"ck2net: AddActionEvent('{actionName}', '{eventName}') registered outside a mod's Configure - refused");
                return false;
            }
            Table host = Host;
            byte added;
            fixed (byte* actionUtf8 = Utf8Z(actionName))
            fixed (byte* eventUtf8 = Utf8Z(eventName))
                added = host.AddActionEvent((nint)actionUtf8, (nint)eventUtf8);
            return added != 0;
        }

        /// <summary>Remembers which mod and script key a body state belongs to.</summary>
        private static void RecordBody(nint state, string kind, string name)
        {
            if (state == 0)
                return;
            string modId = CurrentModId;
            Bodies[state] = new BodyOwner(modId, kind, ScriptKey(name));
        }

        /// <summary>Remembers the mod, definition and slot a decision or event body belongs to.</summary>
        private static void RecordSlot(nint state, string kind, string name, string slot)
        {
            if (state == 0)
                return;
            Bodies[state] = new BodyOwner(CurrentModId, kind, name, slot);
        }

        internal static string CurrentModId => _modId ?? string.Empty;

        internal static string CurrentModPath => _modPath ?? string.Empty;

        internal static void BeginMod(string id)
        {
            _modId = id ?? string.Empty;
            _modPath = null;
        }

        internal static void BeginMod(string id, string modPath)
        {
            _modId = id ?? string.Empty;
            _modPath = modPath ?? string.Empty;
        }

        internal static void EndMod() => _modId = null;

        internal static void ClearModPath() => _modPath = null;

        /// <summary>Registers one decision.</summary>
        /// <summary>The last text a definition recorded for one key, or empty.</summary>
        private static string FieldText(IReadOnlyList<ContentValue> values, string field)
        {
            for (int index = 0; index < values.Count; index += 1)
            {
                if (string.Equals(values[index].Field, field, StringComparison.Ordinal) &&
                    values[index].Value is string text)
                    return text;
            }
            return string.Empty;
        }

        internal static void RegisterDecision(string name, Decision definition)
        {
            string? problem = DecisionNameProblem(name);
            if (problem != null)
                throw new ArgumentException($"'{name}' is not a usable decision name: {problem}", nameof(name));

            string modId = CurrentModId;
            if (modId.Length == 0)
            {
                LogLine(LogLevelError, $"ck2net: decision '{name}' registered outside a mod's Configure - refused");
                return;
            }

            if (Decisions.TryGetValue(name, out (string ModId, Decision Definition) existing))
            {
                LogLine(1, $"ck2net: mod '{modId}': decision '{name}' is already defined by mod '{existing.ModId}' - refused");
                return;
            }

            bool composed = definition.EffectBody != null;
            if (composed && definition.Effect != null)
                LogLine(1, $"ck2net: mod '{modId}': decision '{name}' declares both Effect and EffectBody - EffectBody is used and Effect is ignored");
            EffectStatementPlan? statementPlan = composed
                ? EffectStatementPlan.Compile(definition.EffectBody!, "effect")
                : null;

            Table host = Host;
            nint potentialBody = definition.Potential != null ? TriggerBody(ValueKind.None) : 0;
            nint potentialState = definition.Potential != null ? Store(definition.Potential) : 0;
            nint allowBody = definition.Allow != null ? TriggerBody(ValueKind.None) : 0;
            nint allowState = definition.Allow != null ? Store(definition.Allow) : 0;
            nint effectBody = !composed && definition.Effect != null ? EffectBody(ValueKind.None) : 0;
            nint effectState = !composed && definition.Effect != null ? Store(definition.Effect) : 0;

            var aiStates = new List<(nint State, string Slot)>();
            nint revokeState = 0;
            byte registered = 0;
            byte aiWillDoSet = 1;
            byte revokeSet = 1;
            var scopeStates = new List<(nint State, string Slot)>();
            bool scoped = NeedsScope(definition);
            fixed (byte* nameUtf8 = Utf8Z(name))
            {
                if (scoped)
                {
                    registered = RegisterScoped((nint)nameUtf8, definition, potentialBody,
                        potentialState, allowBody, allowState, effectBody, effectState,
                        scopeStates);
                }
                else
                {
                    registered = host.RegisterDecision((nint)nameUtf8, potentialBody, potentialState,
                        allowBody, allowState, effectBody, effectState);
                }
                if (registered != 0)
                {
                    bool hasScore = definition.AiWillDo.Factor != 1.0f ||
                                    definition.AiWillDo.Trigger != null ||
                                    definition.AiWillDo.Modifier.Count > 0;
                    if (hasScore)
                    {
                        nint triggerBody = 0;
                        nint triggerState = 0;
                        if (definition.AiWillDo.Trigger != null)
                        {
                            triggerBody = TriggerBody(ValueKind.None);
                            triggerState = Store(definition.AiWillDo.Trigger);
                            aiStates.Add((triggerState, "ai_will_do trigger"));
                        }
                        int modifierCount = definition.AiWillDo.Modifier.Count;
                        EventTimeModifierSpec* modifierSpecs =
                            stackalloc EventTimeModifierSpec[modifierCount];
                        for (int index = 0; index < modifierCount; ++index)
                        {
                            EventTimeModifier modifier = definition.AiWillDo.Modifier[index];
                            modifierSpecs[index] = default;
                            modifierSpecs[index].Factor = (int)MathF.Round(modifier.Factor);
                            if (modifier.Trigger != null)
                            {
                                nint state = Store(modifier.Trigger);
                                aiStates.Add((state, $"ai_will_do modifier {index + 1}"));
                                modifierSpecs[index].Body = TriggerBody(ValueKind.None);
                                modifierSpecs[index].State = state;
                            }
                        }
                        aiWillDoSet = host.SetDecisionExtra((nint)nameUtf8, 1,
                            definition.AiWillDo.Factor, triggerBody, triggerState,
                            (nint)modifierSpecs, modifierCount);
                    }
                    if (definition.RevokeAllowed != null)
                    {
                        nint body = TriggerBody(ValueKind.None);
                        revokeState = Store(definition.RevokeAllowed);
                        revokeSet = host.SetDecisionExtra((nint)nameUtf8, 2, 0, body, revokeState,
                                                          0, 0);
                    }
                }
            }

            if (registered == 0)
            {
                ReleaseState(potentialState);
                ReleaseState(allowState);
                ReleaseState(effectState);
                foreach ((nint state, _) in aiStates)
                    ReleaseState(state);
                foreach ((nint state, _) in scopeStates)
                    ReleaseState(state);
                ReleaseState(revokeState);
                if (statementPlan != null)
                {
                    statementPlan.ReleaseStates();
                    statementPlan.FreeKeys();
                }
                return;
            }

            Decisions[name] = (modId, definition);
            foreach ((nint state, string slot) in scopeStates)
                RecordSlot(state, "decision", name, slot);

            string filterText = FieldText(definition.Values, "filter");
            string aiTargetText = FieldText(definition.Values, "ai_target_filter");
            string buttonText = FieldText(definition.Values, "button_name");
            if (filterText.Length > 0 || aiTargetText.Length > 0 || buttonText.Length > 0)
            {
                byte[]? filterUtf8 = NonEmpty(filterText);
                byte[]? aiTargetUtf8 = NonEmpty(aiTargetText);
                byte[]? buttonUtf8 = NonEmpty(buttonText);
                fixed (byte* nameAgain = Utf8Z(name))
                fixed (byte* filterBytes = filterUtf8)
                fixed (byte* aiTargetBytes = aiTargetUtf8)
                fixed (byte* buttonBytes = buttonUtf8)
                {
                    if (host.SetDecisionFields((nint)nameAgain, (nint)filterBytes,
                                               (nint)aiTargetBytes, (nint)buttonBytes) == 0)
                        LogLine(1, $"ck2net: mod '{modId}': decision '{name}' was registered but its filter, ai_target_filter or button_name could not be set");
                }
            }

            int highPriority = FieldFlag(definition.Values, "is_high_prio");
            if (highPriority >= 0)
            {
                fixed (byte* nameAgain = Utf8Z(name))
                {
                    if (host.SetDecisionHighPriority((nint)nameAgain, highPriority) == 0)
                        LogLine(1, $"ck2net: mod '{modId}': decision '{name}' was registered but its is_high_prio could not be set");
                }
            }

            string icon = FieldText(definition.Values, "diplomacy_icon");
            if (icon.Length == 0)
                icon = FieldText(definition.Values, "icon");
            if (icon.Length > 0)
            {
                fixed (byte* nameAgain = Utf8Z(name))
                fixed (byte* iconUtf8 = Utf8Z(icon))
                {
                    if (host.SetDecisionIcon((nint)nameAgain, (nint)iconUtf8) == 0)
                        LogLine(1, $"ck2net: mod '{modId}': decision '{name}' was registered but its icon could not be set - it draws without one");
                }
            }

            RecordSlot(potentialState, "decision", name, "potential");
            RecordSlot(allowState, "decision", name, "allow");
            RecordSlot(effectState, "decision", name, "effect");
            if (statementPlan != null)
            {
                SendEffectStatements(name, -1, statementPlan, "decision", "effect body");
                statementPlan.FreeKeys();
            }

            if (aiWillDoSet == 0)
            {
                foreach ((nint state, _) in aiStates)
                    ReleaseState(state);
                LogLine(1, $"ck2net: mod '{modId}': decision '{name}' slot 'ai_will_do' could not be set - the base decision is registered");
            }
            else
            {
                foreach ((nint state, string slot) in aiStates)
                    RecordSlot(state, "decision", name, slot);
            }
            if (revokeSet == 0)
            {
                ReleaseState(revokeState);
                LogLine(1, $"ck2net: mod '{modId}': decision '{name}' slot 'revoke_allowed' could not be set - the base decision is registered");
            }
            else
            {
                RecordSlot(revokeState, "decision", name, "revoke_allowed");
            }

            if (definition.EffectTooltip is EffectTooltip tooltip)
            {
                if (statementPlan != null && statementPlan.TopLevelCount > 1)
                    LogLine(1, $"ck2net: mod '{modId}': decision '{name}' effect tooltip refused - the composed body holds {statementPlan.TopLevelCount} top-level statements, not one");
                else
                    SetEffectTooltip(name, -1, tooltip);
            }

            if (definition.AllowTooltip is string allowTooltip)
            {
                fixed (byte* nameAgain = Utf8Z(name))
                fixed (byte* tooltipUtf8 = Utf8Z(allowTooltip))
                {
                    if (host.SetDecisionConditionTooltip((nint)nameAgain, (nint)tooltipUtf8) == 0)
                        LogLine(1, $"ck2net: mod '{modId}': decision '{name}' condition tooltip could not be set - the allow condition describes no line");
                }
            }
        }

        /// <summary>True when the decision carries anything the plain entry cannot express: a
        /// section other than `decisions`, a target slot, or one of the third-party keys. The
        /// plain filter, ai_target_filter, button_name and is_high_prio go through
        /// SetDecisionFields and SetDecisionHighPriority after registration, so they do not
        /// force the scoped path.</summary>
        private static bool NeedsScope(Decision definition) =>
            definition.Section != DecisionSection.Decisions ||
            definition.FromPotential != null ||
            definition.ThirdPartyPotential != null ||
            definition.ThirdPartyAllow != null ||
            definition.ThirdPartyScore != null ||
            definition.AiAcceptance != null ||
            FieldText(definition.Values, "third_party_filter").Length > 0 ||
            FieldText(definition.Values, "ai_third_party_filter").Length > 0 ||
            FieldText(definition.Values, "third_party").Length > 0;

        /// <summary>One of the two target-direction words: "from" is the taker (the ctor's
        /// default), "root" the target; anything else leaves the ctor's value.</summary>
        private static int ThirdPartyWord(string word) =>
            word == "from" ? 1 : (word == "root" ? 0 : -1);

        /// <summary>The UTF-8 form of a recorded string, or null when the key is absent.</summary>
        private static byte[]? NonEmpty(string text) => text.Length > 0 ? Utf8Z(text) : null;

        /// <summary>A recorded flag that can be absent: -1 leaves the engine's own default.</summary>
        private static int FieldFlag(IReadOnlyList<ContentValue> values, string field)
        {
            for (int index = 0; index < values.Count; index += 1)
            {
                if (!string.Equals(values[index].Field, field, StringComparison.Ordinal))
                    continue;
                return values[index].Value is bool flag ? (flag ? 1 : 0) : -1;
            }
            return -1;
        }

        /// <summary>The scoped registration: section word, the two third-party filters,
        /// third_party, and the five target slots. Every body/state pair it stores is added to
        /// `states` so a refused registration can release them, exactly as the plain entry's
        /// callers do. Filter, ai_target_filter and button_name are sent by SetDecisionFields
        /// after the registration succeeds.</summary>
        private static unsafe byte RegisterScoped(nint nameUtf8, Decision definition,
            nint potentialBody, nint potentialState, nint allowBody, nint allowState,
            nint effectBody, nint effectState, List<(nint State, string Slot)> states)
        {
            Table host = Host;
            IReadOnlyList<ContentValue> values = definition.Values;
            var spec = new DecisionScopeSpecNative
            {
                SectionToken = (int)definition.Section,
                ThirdPartyFrom = ThirdPartyWord(FieldText(values, "third_party")),
                ShowThirdPartyScore = FieldFlag(values, "show_third_party_score"),
                ShowThirdPartyPotential = FieldFlag(values, "show_third_party_potential"),
                AcceptanceThreshold = definition.AiAcceptance?.YesThreshold ?? 0,
                AcceptanceShowMaybe = definition.AiAcceptance?.ShowMaybeForHuman is bool maybe
                    ? (maybe ? 1 : 0)
                    : -1,
                ThirdPartyScoreFactor = definition.ThirdPartyScore != null
                    ? (int)MathF.Round(definition.ThirdPartyScore.Factor)
                    : -1,
                AcceptanceFactor = definition.AiAcceptance != null
                    ? (int)MathF.Round(definition.AiAcceptance.Factor)
                    : -1,
            };

            if (definition.FromPotential != null)
            {
                spec.FromPotentialBody = TriggerBody(ValueKind.None);
                spec.FromPotentialState = Store(definition.FromPotential);
                states.Add((spec.FromPotentialState, "from_potential"));
            }
            if (definition.ThirdPartyPotential != null)
            {
                spec.ThirdPartyPotentialBody = TriggerBody(ValueKind.None);
                spec.ThirdPartyPotentialState = Store(definition.ThirdPartyPotential);
                states.Add((spec.ThirdPartyPotentialState, "third_party_potential"));
            }
            if (definition.ThirdPartyAllow != null)
            {
                spec.ThirdPartyAllowBody = TriggerBody(ValueKind.None);
                spec.ThirdPartyAllowState = Store(definition.ThirdPartyAllow);
                states.Add((spec.ThirdPartyAllowState, "third_party_allow"));
            }

            int scoreCount = definition.ThirdPartyScore?.Modifier.Count ?? 0;
            EventTimeModifierSpec* scoreSpecs = stackalloc EventTimeModifierSpec[scoreCount];
            if (definition.ThirdPartyScore is DecisionScore score)
            {
                if (score.Trigger != null)
                {
                    spec.ThirdPartyScoreBody = TriggerBody(ValueKind.None);
                    spec.ThirdPartyScoreState = Store(score.Trigger);
                    states.Add((spec.ThirdPartyScoreState, "third_party_score trigger"));
                }
                for (int index = 0; index < scoreCount; ++index)
                    FillScoreSpec(score.Modifier[index], scoreSpecs + index, index,
                        "third_party_score", states);
                spec.ThirdPartyScoreSpecs = (nint)scoreSpecs;
                spec.ThirdPartyScoreSpecCount = scoreCount;
            }

            int acceptanceCount = definition.AiAcceptance?.Modifier.Count ?? 0;
            EventTimeModifierSpec* acceptanceSpecs = stackalloc EventTimeModifierSpec[acceptanceCount];
            if (definition.AiAcceptance is AcceptanceScore acceptance)
            {
                if (acceptance.Trigger != null)
                {
                    spec.AcceptanceBody = TriggerBody(ValueKind.None);
                    spec.AcceptanceState = Store(acceptance.Trigger);
                    states.Add((spec.AcceptanceState, "ai_acceptance trigger"));
                }
                for (int index = 0; index < acceptanceCount; ++index)
                    FillScoreSpec(acceptance.Modifier[index], acceptanceSpecs + index, index,
                        "ai_acceptance", states);
                spec.AcceptanceSpecs = (nint)acceptanceSpecs;
                spec.AcceptanceSpecCount = acceptanceCount;
            }

            byte[]? thirdParty = NonEmpty(FieldText(values, "third_party_filter"));
            byte[]? aiThirdParty = NonEmpty(FieldText(values, "ai_third_party_filter"));
            fixed (byte* thirdPartyText = thirdParty)
            fixed (byte* aiThirdPartyText = aiThirdParty)
            {
                spec.ThirdPartyFilter = (nint)thirdPartyText;
                spec.AiThirdPartyFilter = (nint)aiThirdPartyText;
                return host.RegisterDecisionScoped(nameUtf8, potentialBody, potentialState,
                    allowBody, allowState, effectBody, effectState, (nint)(&spec));
            }
        }

        /// <summary>One 0x68 entry of a target score block: factor in thousandths, then the trigger
        /// body/state pair when the entry has one.</summary>
        private static unsafe void FillScoreSpec(EventTimeModifier modifier,
            EventTimeModifierSpec* slot, int index, string block,
            List<(nint State, string Slot)> states)
        {
            *slot = default;
            slot->Factor = (int)MathF.Round(modifier.Factor);
            if (modifier.Trigger == null)
                return;
            nint state = Store(modifier.Trigger);
            states.Add((state, $"{block} modifier {index + 1}"));
            slot->Body = TriggerBody(ValueKind.None);
            slot->State = state;
        }

        /// <summary>The script-key rule of docs/ck2net.md, applied to a decision or event name: lower-case [a-z0-9_.], no leading digit or hyphen, at most 511 bytes.</summary>
        private static string? DecisionNameProblem(string text)
        {
            if (text.Length == 0)
                return "empty";
            if (text[0] >= '0' && text[0] <= '9')
                return "starts with a digit - the lexer reads a number";
            if (text[0] == '-')
                return "starts with a hyphen - the lexer reads a number";
            if (text.Length > 511)
                return "is longer than a token's text (511 bytes)";

            foreach (char ch in text)
            {
                bool lower = ch >= 'a' && ch <= 'z';
                bool digit = ch >= '0' && ch <= '9';
                if (!lower && !digit && ch != '_' && ch != '.')
                {
                    if (ch >= 'A' && ch <= 'Z')
                        return "has an upper-case letter - the match is case-sensitive";
                    return "has a character outside [a-z0-9_.]";
                }
            }
            return null;
        }
    }
}
