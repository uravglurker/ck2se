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
        /// <summary>Claims a script namespace during Configure; the engine range is taken at
        /// apply, ahead of its events in FIFO order.</summary>
        internal static EventNamespace QueueNamespace(string name)
        {
            ArgumentNullException.ThrowIfNull(name);

            string? problem = DecisionNameProblem(name);
            if (problem != null)
                throw new ArgumentException($"'{name}' is not a usable namespace name: {problem}", nameof(name));
            if (name.IndexOf('.') >= 0)
                throw new ArgumentException($"'{name}' is not a usable namespace name: a namespace name is the part before the dot", nameof(name));

            string modId = CurrentModId;
            if (modId.Length == 0)
            {
                LogLine(LogLevelError, $"ck2net: event namespace '{name}' registered outside a mod's Configure - refused");
                return new EventNamespace(name, -1, string.Empty, false);
            }

            if (Namespaces.TryGetValue(name, out NamespaceClaim? existing))
            {
                if (!string.Equals(existing.OwnerModId, modId, StringComparison.Ordinal))
                {
                    LogLine(LogLevelError,
                        $"ck2net: mod '{modId}': event namespace '{name}' is already declared by mod '{existing.OwnerModId}' - refused");
                    return new EventNamespace(name, -1, existing.OwnerModId, false);
                }
                return existing.Handle;
            }

            var handle = new EventNamespace(name, -1, modId, true);
            Namespaces[name] = new NamespaceClaim(modId, handle);
            Pending.Add(new PendingNamespace(modId, name, handle));
            return handle;
        }

        private static void ApplyNamespace(PendingNamespace pending)
        {
            nint text = Marshal.StringToCoTaskMemUTF8(pending.Name);
            int baseId;
            try
            {
                baseId = Host.RegisterEventNamespace(text);
            }
            finally
            {
                Marshal.FreeCoTaskMem(text);
            }

            EventNamespace handle = pending.Handle;
            NamespaceClaim? claim =
                Namespaces.TryGetValue(pending.Name, out NamespaceClaim? existing) &&
                ReferenceEquals(existing.Handle, handle)
                    ? existing
                    : null;
            if (baseId < 0)
            {
                handle.Base = -1;
                handle.Accepted = false;
                if (claim != null && claim.Pending)
                    Namespaces.Remove(pending.Name);
                return;
            }
            handle.Base = baseId;
            handle.Accepted = true;
            if (claim != null)
                claim.Pending = false;
        }

        /// <summary>Records one event at the namespace's ordinal during Configure: the name,
        /// owner, ordinal, time and option-body checks run here; registration replays at apply.</summary>
        internal static unsafe void QueueEvent(string name, EventNamespace range, int ordinal,
                                                  Event definition)
        {
            ArgumentNullException.ThrowIfNull(definition);
            ArgumentNullException.ThrowIfNull(range);

            string? problem = DecisionNameProblem(name);
            if (problem != null)
                throw new ArgumentException($"'{name}' is not a usable event name: {problem}", nameof(name));

            string modId = CurrentModId;
            if (modId.Length == 0)
            {
                LogLine(LogLevelError, $"ck2net: event '{name}' registered outside a mod's Configure - refused");
                return;
            }

            if (!range.IsValid)
            {
                LogLine(1, $"ck2net: mod '{modId}': event '{name}' at {range.Name}.{ordinal} refused - namespace '{range.Name}' has no id range in this load");
                return;
            }
            if (!string.Equals(range.OwnerModId, modId, StringComparison.Ordinal))
            {
                LogLine(LogLevelError,
                    $"ck2net: event '{name}' (mod '{modId}') refused: namespace '{range.Name}' was not declared by this mod - call Namespace first");
                return;
            }
            if (ordinal < 0 || ordinal >= 100000)
            {
                LogLine(1, $"ck2net: mod '{modId}': event '{name}' refused - ordinal {ordinal} is outside the 0..99999 ids a namespace block numbers");
                return;
            }

            string? timeProblem = ResolveEventTime(definition, out int timeKind, out int timeDays);
            if (timeProblem != null)
            {
                LogLine(1, $"ck2net: mod '{modId}': event '{name}' declares {timeProblem} - refused");
                return;
            }

            int count = definition.Options.Count;
            var statementPlans = new EffectStatementPlan?[count];
            try
            {
                for (int index = 0; index < count; ++index)
                {
                    EventOption option = definition.Options[index];
                    bool composed = option.EffectBody != null;
                    if (composed && option.Effect != null)
                        LogLine(1, $"ck2net: mod '{modId}': event '{name}' option {index + 1} declares both Effect and EffectBody - EffectBody is used and Effect is ignored");
                    if (composed)
                    {
                        statementPlans[index] = EffectStatementPlan.Compile(option.EffectBody!,
                            $"option {index + 1} effect");
                    }
                }
            }
            catch
            {
                ReleasePendingPlans(statementPlans);
                throw;
            }

            Pending.Add(new PendingEvent(modId, name, range, ordinal, definition, statementPlans,
                timeKind, timeDays));
        }

        private static void ApplyEvent(PendingEvent pending)
        {
            string name = pending.Name;
            EventNamespace range = pending.Range;
            int ordinal = pending.Ordinal;
            Event definition = pending.Definition;
            EffectStatementPlan?[] statementPlans = pending.StatementPlans;
            int timeKind = pending.TimeKind;
            int timeDays = pending.TimeDays;
            string modId = pending.ModId;

            if (!range.IsValid)
            {
                LogLine(1, $"ck2net: mod '{modId}': event '{name}' at {range.Name}.{ordinal} refused - namespace '{range.Name}' has no id range in this load");
                ReleasePendingPlans(statementPlans);
                return;
            }

            var allocated = new List<nint>();
            nint Utf8(string? text)
            {
                if (text == null)
                    return 0;
                nint pointer = Marshal.StringToCoTaskMemUTF8(text);
                allocated.Add(pointer);
                return pointer;
            }

            byte registered = 0;
            int count = definition.Options.Count;
            var states = new List<nint>(count * 2 + 1);
            var slots = new List<(nint State, string Slot)>(count * 2 + 1);
            var statementSent = new bool[count];
            try
            {
                nint nameText = Utf8(name);
                nint titleText = Utf8(definition.Title);
                nint descText = Utf8(definition.Desc);
                nint namespaceText = Utf8(range.Name);

                nint triggerBody = 0;
                nint triggerState = 0;
                if (definition.Trigger != null)
                {
                    triggerBody = TriggerBody(ValueKind.None);
                    triggerState = Store(definition.Trigger);
                    states.Add(triggerState);
                    slots.Add((triggerState, "trigger"));
                }

                nint immediateBody = 0;
                nint immediateState = 0;
                if (definition.Immediate != null)
                {
                    immediateBody = EffectBody(ValueKind.None);
                    immediateState = Store(definition.Immediate);
                    states.Add(immediateState);
                }

                EventOptionSpec* specs = stackalloc EventOptionSpec[count];
                for (int index = 0; index < count; ++index)
                {
                    EventOption option = definition.Options[index];
                    specs[index] = default;
                    specs[index].Text = Utf8(option.Text);
                    if (statementPlans[index] == null && option.Effect != null)
                    {
                        nint state = Store(option.Effect);
                        states.Add(state);
                        slots.Add((state, $"option {index + 1} effect"));
                        specs[index].Body = EffectBody(ValueKind.None);
                        specs[index].State = state;
                    }
                    if (option.Trigger != null)
                    {
                        nint state = Store(option.Trigger);
                        states.Add(state);
                        slots.Add((state, $"option {index + 1} trigger"));
                        specs[index].TriggerBody = TriggerBody(ValueKind.None);
                        specs[index].TriggerState = state;
                    }
                }

                int timeModifierCount = timeKind != 0 ? definition.MeanTimeToHappenModifier.Count : 0;
                EventTimeModifierSpec* timeSpecs =
                    stackalloc EventTimeModifierSpec[timeModifierCount];
                for (int index = 0; index < timeModifierCount; ++index)
                {
                    EventTimeModifier modifier = definition.MeanTimeToHappenModifier[index];
                    timeSpecs[index] = default;
                    timeSpecs[index].Factor = (int)MathF.Round(modifier.Factor);
                    if (modifier.Trigger != null)
                    {
                        nint state = Store(modifier.Trigger);
                        states.Add(state);
                        slots.Add((state, $"mean_time_to_happen modifier {index + 1}"));
                        timeSpecs[index].Body = TriggerBody(ValueKind.None);
                        timeSpecs[index].State = state;
                    }
                }

                Table host = Host;
                int hideWindow = definition.HideWindow ? 1 : 0;
                registered = host.RegisterEventAt(nameText, namespaceText, ordinal, titleText, descText,
                    triggerBody, triggerState, hideWindow, (nint)specs, count);

                if (registered != 0)
                {
                    string picture = FieldText(definition, "picture");
                    string border = FieldText(definition, "border");
                    if ((picture.Length > 0 || border.Length > 0) &&
                        host.SetEventVisuals(nameText,
                            picture.Length > 0 ? Utf8(picture) : 0,
                            border.Length > 0 ? Utf8(border) : 0) == 0)
                    {
                        LogLine(1, $"ck2net: mod '{modId}': event '{name}' was registered but its picture/border could not be set - it opens with neither");
                    }
                }

                if (registered != 0 && host.SetEventKind(nameText, (int)definition.Kind) == 0)
                {
                    LogLine(1, $"ck2net: mod '{modId}': event '{name}' was registered but its kind could not be set - it opens the character window");
                }

                if (registered != 0 && timeKind != 0 &&
                    host.SetEventTime(nameText, timeKind, timeDays) == 0)
                {
                    LogLine(1, $"ck2net: mod '{modId}': event '{name}' was registered but its mean_time_to_happen could not be set - it fires only when named");
                }
                else if (registered != 0 && timeKind != 0 && timeModifierCount > 0 &&
                         host.SetEventTimeModifiers(nameText, (nint)timeSpecs, timeModifierCount) == 0)
                {
                    LogLine(1, $"ck2net: mod '{modId}': event '{name}' was registered with mean_time_to_happen but its modifier entries could not be set - the base MTTH still applies");
                }

                // After the time block: the author's value is the last word on event+0x2C1 bit0.
                int triggeredOnly = ResolveTriggeredOnly(definition);
                if (registered != 0 && triggeredOnly >= 0 &&
                    host.SetEventTriggeredOnly(nameText, triggeredOnly) == 0)
                {
                    LogLine(1, $"ck2net: mod '{modId}': event '{name}' was registered but its is_triggered_only could not be set - the event keeps the value the build left it");
                }

                if (registered != 0)
                {
                    int maxOptionModifiers = 0;
                    for (int index = 0; index < count; ++index)
                    {
                        maxOptionModifiers = Math.Max(maxOptionModifiers,
                            definition.Options[index].AiChance.Modifier.Count);
                    }
                    EventTimeModifierSpec* optionSpecs =
                        stackalloc EventTimeModifierSpec[maxOptionModifiers];
                    for (int index = 0; index < count; ++index)
                    {
                        EventOption option = definition.Options[index];
                        if (option.AiChance.Factor == 1.0f && option.AiChance.Trigger == null &&
                            option.AiChance.Modifier.Count == 0)
                            continue;
                        var optionStates = new List<(nint State, string Slot)>();
                        nint optionTriggerBody = 0;
                        nint optionTriggerState = 0;
                        if (option.AiChance.Trigger != null)
                        {
                            optionTriggerBody = TriggerBody(ValueKind.None);
                            optionTriggerState = Store(option.AiChance.Trigger);
                            optionStates.Add((optionTriggerState, $"option {index + 1} ai_chance trigger"));
                        }
                        int optionModifierCount = option.AiChance.Modifier.Count;
                        for (int m = 0; m < optionModifierCount; ++m)
                        {
                            EventTimeModifier modifier = option.AiChance.Modifier[m];
                            optionSpecs[m] = default;
                            optionSpecs[m].Factor = (int)MathF.Round(modifier.Factor);
                            if (modifier.Trigger != null)
                            {
                                nint state = Store(modifier.Trigger);
                                optionStates.Add((state, $"option {index + 1} ai_chance modifier {m + 1}"));
                                optionSpecs[m].Body = TriggerBody(ValueKind.None);
                                optionSpecs[m].State = state;
                            }
                        }
                        byte set = host.SetEventOptionScore(nameText, index, option.AiChance.Factor,
                            optionTriggerBody, optionTriggerState, (nint)optionSpecs,
                            optionModifierCount);
                        if (set == 0)
                        {
                            foreach ((nint state, _) in optionStates)
                                ReleaseState(state);
                            LogLine(1, $"ck2net: mod '{modId}': event '{name}' option {index + 1} slot 'ai_chance' could not be set - the option keeps its default chance");
                        }
                        else
                        {
                            foreach ((nint state, string slot) in optionStates)
                                RecordSlot(state, "event", name, slot);
                        }
                    }
                }

                if (registered == 0)
                {
                    foreach (nint state in states)
                        ReleaseState(state);
                }
                else
                {
                    foreach ((nint state, string slot) in slots)
                        RecordSlot(state, "event", name, slot);

                    if (definition.Immediate != null)
                    {
                        if (host.SetEventImmediate(nameText, immediateBody, immediateState) == 0)
                        {
                            ReleaseState(immediateState);
                            LogLine(1, $"ck2net: mod '{modId}': event '{name}' was registered but its immediate body was refused - the event fires without it");
                        }
                        else
                        {
                            RecordSlot(immediateState, "event", name, "immediate");
                        }
                    }

                    for (int index = 0; index < count; ++index)
                    {
                        if (statementPlans[index] is EffectStatementPlan plan &&
                            SendEffectStatements(name, index, plan, "event",
                                $"option {index + 1} effect body"))
                            statementSent[index] = true;
                    }

                    for (int index = 0; index < count; ++index)
                    {
                        EventOption option = definition.Options[index];
                        if (option.EffectTooltip is not EffectTooltip optionTooltip)
                            continue;
                        if (statementPlans[index] is EffectStatementPlan optionPlan &&
                            optionPlan.TopLevelCount > 1)
                            LogLine(1, $"ck2net: mod '{modId}': event '{name}' option {index + 1} effect tooltip refused - the composed body holds {optionPlan.TopLevelCount} top-level statements, not one");
                        else
                            SetEffectTooltip(name, index, optionTooltip);
                    }
                }
            }
            finally
            {
                for (int index = 0; index < count; ++index)
                {
                    if (statementPlans[index] is EffectStatementPlan plan)
                    {
                        if (!statementSent[index])
                            plan.ReleaseStates();
                        plan.FreeKeys();
                    }
                }
                foreach (nint pointer in allocated)
                    Marshal.FreeCoTaskMem(pointer);
            }
        }

        private static void ReleasePendingPlans(EffectStatementPlan?[] statementPlans)
        {
            foreach (EffectStatementPlan? plan in statementPlans)
            {
                if (plan == null)
                    continue;
                plan.ReleaseStates();
                plan.FreeKeys();
            }
        }

        /// <summary>The last text a definition recorded for one key, or empty: picture and border are single strings.</summary>
        private static string FieldText(Event definition, string field)
        {
            IReadOnlyList<ContentValue> values = definition.Values;
            for (int index = 0; index < values.Count; index += 1)
            {
                if (string.Equals(values[index].Field, field, StringComparison.Ordinal) &&
                    values[index].Value is string text)
                    return text;
            }
            return string.Empty;
        }

        /// <summary>The author's is_triggered_only: 1 yes, 0 no, -1 the definition never mentions it. The bag's bool cannot tell false from unset; its values list can.</summary>
        private static int ResolveTriggeredOnly(Event definition)
        {
            IReadOnlyList<ContentValue> values = definition.Values;
            for (int index = 0; index < values.Count; index += 1)
            {
                if (string.Equals(values[index].Field, "is_triggered_only", StringComparison.Ordinal))
                    return definition.IsTriggeredOnly ? 1 : 0;
            }
            return -1;
        }

        /// <summary>The time block an event declares, as a refusal reason or as a (kind, days) pair. mean_time_to_happen is supported: the event stops being triggered-only.</summary>
        private static string? ResolveEventTime(Event definition, out int timeKind, out int timeDays)
        {
            timeKind = 0;
            timeDays = 0;
            bool hasMeanTime = false;
            bool hasWeight = false;
            int days = 0;
            IReadOnlyList<ContentValue> values = definition.Values;
            for (int index = 0; index < values.Count; index += 1)
            {
                ContentValue value = values[index];
                string field = value.Field;
                if (field.StartsWith("weight_multiplier", StringComparison.Ordinal))
                {
                    hasWeight = true;
                    continue;
                }
                if (!field.StartsWith("mean_time_to_happen", StringComparison.Ordinal))
                    continue;
                hasMeanTime = true;
                int number = value.Value is int integer ? integer : Convert.ToInt32(value.Value ?? 0);
                days = field switch
                {
                    "mean_time_to_happen.months" => number * 30,
                    "mean_time_to_happen.years" => number * 365,
                    _ => number,
                };
            }
            if (hasMeanTime && hasWeight)
                return "both mean_time_to_happen and weight_multiplier";
            if (hasWeight)
                return "weight_multiplier";
            if (!hasMeanTime)
                return null;
            if (days < 1)
                return "mean_time_to_happen with no days";
            timeKind = 1;
            timeDays = days;
            return null;
        }

        internal static byte FireEvent(string name, nint character)
        {
            Table host = Host;
            fixed (byte* nameUtf8 = Utf8Z(name))
                return host.FireEvent((nint)nameUtf8, character);
        }

        internal static byte FireEventFrom(string name, nint character, nint from)
        {
            Table host = Host;
            fixed (byte* nameUtf8 = Utf8Z(name))
                return host.FireEventFrom((nint)nameUtf8, character, from);
        }

        internal static byte FireEventDelayed(string name, nint character, int days, int random)
        {
            Table host = Host;
            fixed (byte* nameUtf8 = Utf8Z(name))
                return host.FireEventDelayed((nint)nameUtf8, character, days, random);
        }

        /// <summary>One save: the object (a province id as the pointer) and the kind whose payload slot the engine's arm reads.</summary>
        internal static void SaveEventTarget(nint objectPointer, string name, ScopeKind kind)
        {
            Table host = Host;
            fixed (byte* nameUtf8 = Utf8Z(name))
                host.SaveEventTarget(objectPointer, (nint)nameUtf8, (int)kind);
        }

        /// <summary>The generic read: one resolve; a kind other than T's answers default with no line.</summary>
        internal static T EventTargetValue<T>(nint character, string name) where T : struct, IScopeHandle<T>
        {
            nint pointer = EventTargetPointer(character, name, out ScopeKind kind);
            if (kind != T.Kind || pointer == 0)
                return default;
            return T.FromScope(new Scope(pointer, kind, HandleId(pointer, kind)));
        }

        /// <summary>The erased read: one resolve; Kind says what the entry holds, and only "nothing" is the default scope.</summary>
        internal static Scope EventTargetScope(nint character, string name)
        {
            nint pointer = EventTargetPointer(character, name, out ScopeKind kind);
            if (kind == ScopeKind.None)
                return default;
            return new Scope(pointer, kind, HandleId(pointer, kind));
        }

        /// <summary>One read: the kind the entry's populated slot names, and the object for it (a province id as the pointer).</summary>
        private static nint EventTargetPointer(nint character, string name, out ScopeKind kind)
        {
            Table host = Host;
            int kindNumber = 0;
            nint pointer = 0;
            int byteCount = Encoding.UTF8.GetByteCount(name);
            if (byteCount <= MaxKeyBytes)
            {
                byte* utf8 = stackalloc byte[byteCount + 1];
                Encoding.UTF8.GetBytes(name.AsSpan(), new Span<byte>(utf8, byteCount));
                utf8[byteCount] = 0;
                pointer = host.ResolveEventTarget(character, (nint)utf8, (nint)(&kindNumber));
            }
            else
            {
                byte[] utf8 = Utf8Z(name);
                fixed (byte* text = utf8)
                    pointer = host.ResolveEventTarget(character, (nint)text, (nint)(&kindNumber));
            }
            kind = (ScopeKind)kindNumber;
            return pointer;
        }
    }
}
