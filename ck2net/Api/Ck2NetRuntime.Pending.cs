using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        // One FIFO queue per Configure: record phase validation runs inside Configure and the
        // host-facing calls replay after Configure returns, in call order.
        private static readonly List<PendingOp> Pending = new();

        // Mode-5 score value defines queued by the configuring mod answer HasScoreValue until
        // the define applies.
        private static readonly HashSet<string> PendingScoreNames = new(StringComparer.Ordinal);

        // Every namespace claim seen so far (pending or applied), for ownership checks.
        private static readonly Dictionary<string, NamespaceClaim> Namespaces =
            new(StringComparer.Ordinal);

        private sealed class NamespaceClaim
        {
            internal NamespaceClaim(string ownerModId, EventNamespace handle)
            {
                OwnerModId = ownerModId;
                Handle = handle;
            }

            internal string OwnerModId { get; }

            internal EventNamespace Handle { get; }

            internal bool Pending { get; set; } = true;
        }

        private abstract class PendingOp
        {
            protected PendingOp(string modId)
            {
                ModId = modId;
            }

            internal string ModId { get; }

            internal abstract string Label { get; }

            internal abstract string Target { get; }

            internal abstract void Apply();

            internal virtual void Discard()
            {
            }
        }

        private sealed class PendingTrigger : PendingOp
        {
            internal PendingTrigger(string modId, string name, ValueKind valueKind, nint body,
                nint state) : base(modId)
            {
                Name = name;
                ValueKind = valueKind;
                Body = body;
                State = state;
            }

            internal string Name { get; }

            internal ValueKind ValueKind { get; }

            internal nint Body { get; }

            internal nint State { get; }

            internal override string Label => "trigger";

            internal override string Target => Name;

            internal override void Apply()
            {
                Table host = Host;
                byte registered;
                fixed (byte* nameUtf8 = Utf8Z(Name))
                    registered = host.RegisterTrigger((nint)nameUtf8, (int)ValueKind, Body, State);
                if (registered == 0)
                {
                    ReleaseState(State);
                    return;
                }
                RecordBody(ModId, State, "trigger", Name);
            }

            internal override void Discard() => ReleaseState(State);
        }

        private sealed class PendingEffect : PendingOp
        {
            internal PendingEffect(string modId, string name, ValueKind valueKind, nint body,
                nint state) : base(modId)
            {
                Name = name;
                ValueKind = valueKind;
                Body = body;
                State = state;
            }

            internal string Name { get; }

            internal ValueKind ValueKind { get; }

            internal nint Body { get; }

            internal nint State { get; }

            internal override string Label => "effect";

            internal override string Target => Name;

            internal override void Apply()
            {
                Table host = Host;
                byte registered;
                fixed (byte* nameUtf8 = Utf8Z(Name))
                    registered = host.RegisterEffect((nint)nameUtf8, (int)ValueKind, Body, State);
                if (registered == 0)
                {
                    ReleaseState(State);
                    return;
                }
                RecordBody(ModId, State, "effect", Name);
            }

            internal override void Discard() => ReleaseState(State);
        }

        private sealed class PendingOverride : PendingOp
        {
            internal PendingOverride(string modId, string key, bool effect, bool wrap, nint body,
                nint state) : base(modId)
            {
                Key = key;
                Effect = effect;
                Wrap = wrap;
                Body = body;
                State = state;
            }

            internal string Key { get; }

            internal bool Effect { get; }

            internal bool Wrap { get; }

            internal nint Body { get; }

            internal nint State { get; }

            private string KindName =>
                Effect
                    ? (Wrap ? "effect wrap" : "effect override")
                    : (Wrap ? "trigger wrap" : "trigger override");

            internal override string Label => KindName;

            internal override string Target => Key;

            internal override void Apply()
            {
                Table host = Host;
                byte registered;
                fixed (byte* keyUtf8 = Utf8Z(Key))
                {
                    registered = Effect
                        ? host.RegisterEffectOverride((nint)keyUtf8, Wrap ? 1 : 0, Body, State)
                        : host.RegisterTriggerOverride((nint)keyUtf8, Wrap ? 1 : 0, Body, State);
                }
                if (registered == 0)
                {
                    ReleaseState(State);
                    return;
                }
                RecordOverrideBody(ModId, State, KindName, Key);
            }

            internal override void Discard() => ReleaseState(State);
        }

        private sealed class PendingScoreValue : PendingOp
        {
            internal PendingScoreValue(string modId, string name, int mode, nint body, nint state,
                string kind) : base(modId)
            {
                Name = name;
                Mode = mode;
                Body = body;
                State = state;
                Kind = kind;
            }

            internal string Name { get; }

            internal int Mode { get; }

            internal nint Body { get; }

            internal nint State { get; }

            internal string Kind { get; }

            internal override string Label => Kind;

            internal override string Target => Name;

            internal override void Apply()
            {
                Table host = Host;
                byte registered;
                fixed (byte* nameUtf8 = Utf8Z(Name))
                    registered = host.RegisterScoreValue((nint)nameUtf8, Mode, Body, State);
                if (registered == 0)
                {
                    if (Mode == 5)
                        PendingScoreNames.Remove(Name);
                    ReleaseState(State);
                    return;
                }
                RecordOverrideBody(ModId, State, Kind, Name);
            }

            internal override void Discard()
            {
                if (Mode == 5)
                    PendingScoreNames.Remove(Name);
                ReleaseState(State);
            }
        }

        private sealed class PendingModifierProvider : PendingOp
        {
            internal PendingModifierProvider(string modId, string id, nint body, nint state)
                : base(modId)
            {
                Id = id;
                Body = body;
                State = state;
            }

            internal string Id { get; }

            internal nint Body { get; }

            internal nint State { get; }

            internal override string Label => "modifier provider";

            internal override string Target => Id;

            internal override void Apply()
            {
                if (ModifierProviderTaken(ModId, Id))
                {
                    LogLine(LogLevelError,
                        $"ck2net: mod '{ModId}': modifier provider '{Id}' refused: this mod already registered a provider under that id - the first registration wins");
                    ReleaseState(State);
                    return;
                }
                Table host = Host;
                byte registered;
                fixed (byte* idUtf8 = Utf8Z(Id))
                    registered = host.RegisterModifierProvider((nint)idUtf8, Body, State);
                if (registered == 0)
                {
                    ReleaseState(State);
                    return;
                }
                RecordBody(ModId, State, "modifier provider", Id);
                ModifierProviderList.Add((ModId, Id));
            }

            internal override void Discard() => ReleaseState(State);
        }

        private sealed class PendingAction : PendingOp
        {
            internal PendingAction(string modId, string name, nint body, nint state) : base(modId)
            {
                Name = name;
                Body = body;
                State = state;
            }

            internal string Name { get; }

            internal nint Body { get; }

            internal nint State { get; }

            internal override string Label => "action";

            internal override string Target => Name;

            internal override void Apply()
            {
                Table host = Host;
                byte registered;
                fixed (byte* nameUtf8 = Utf8Z(Name))
                    registered = host.RegisterAction((nint)nameUtf8, Body, State);
                if (registered == 0)
                {
                    ReleaseState(State);
                    return;
                }
                RecordBody(ModId, State, "action", Name);
            }

            internal override void Discard() => ReleaseState(State);
        }

        private sealed class PendingAddActionEvent : PendingOp
        {
            internal PendingAddActionEvent(string modId, string actionName, string eventName)
                : base(modId)
            {
                ActionName = actionName;
                EventName = eventName;
            }

            internal string ActionName { get; }

            internal string EventName { get; }

            internal override string Label => "action event";

            internal override string Target => ActionName;

            internal override void Apply()
            {
                Table host = Host;
                fixed (byte* actionUtf8 = Utf8Z(ActionName))
                fixed (byte* eventUtf8 = Utf8Z(EventName))
                    host.AddActionEvent((nint)actionUtf8, (nint)eventUtf8);
            }
        }

        private sealed class PendingDecision : PendingOp
        {
            internal PendingDecision(string modId, string name, Decision definition,
                EffectStatementPlan? statementPlan) : base(modId)
            {
                Name = name;
                Definition = definition;
                StatementPlan = statementPlan;
            }

            internal string Name { get; }

            internal Decision Definition { get; }

            internal EffectStatementPlan? StatementPlan { get; }

            internal override string Label => "decision";

            internal override string Target => Name;

            internal override void Apply() => ApplyDecision(this);

            internal override void Discard()
            {
                if (StatementPlan != null)
                {
                    StatementPlan.ReleaseStates();
                    StatementPlan.FreeKeys();
                }
            }
        }

        private sealed class PendingNamespace : PendingOp
        {
            internal PendingNamespace(string modId, string name, EventNamespace handle)
                : base(modId)
            {
                Name = name;
                Handle = handle;
            }

            internal string Name { get; }

            internal EventNamespace Handle { get; }

            internal override string Label => "event namespace";

            internal override string Target => Name;

            internal override void Apply() => ApplyNamespace(this);

            internal override void Discard()
            {
                Handle.Base = -1;
                Handle.Accepted = false;
                if (Namespaces.TryGetValue(Name, out NamespaceClaim? claim) &&
                    ReferenceEquals(claim.Handle, Handle) && claim.Pending)
                    Namespaces.Remove(Name);
            }
        }

        private sealed class PendingEvent : PendingOp
        {
            internal PendingEvent(string modId, string name, EventNamespace range, int ordinal,
                Event definition, EffectStatementPlan?[] statementPlans, int timeKind, int timeDays)
                : base(modId)
            {
                Name = name;
                Range = range;
                Ordinal = ordinal;
                Definition = definition;
                StatementPlans = statementPlans;
                TimeKind = timeKind;
                TimeDays = timeDays;
            }

            internal string Name { get; }

            internal EventNamespace Range { get; }

            internal int Ordinal { get; }

            internal Event Definition { get; }

            internal EffectStatementPlan?[] StatementPlans { get; }

            internal int TimeKind { get; }

            internal int TimeDays { get; }

            internal override string Label => "event";

            internal override string Target => Name;

            internal override void Apply() => ApplyEvent(this);

            internal override void Discard()
            {
                foreach (EffectStatementPlan? plan in StatementPlans)
                {
                    if (plan == null)
                        continue;
                    plan.ReleaseStates();
                    plan.FreeKeys();
                }
            }
        }

        /// <summary>Replays the configuring mod's queued registrations in call order. A
        /// Configure that returned normally is never rejected here: one failed operation is
        /// logged and the rest still run.</summary>
        internal static void ApplyPending()
        {
            if (Pending.Count == 0)
                return;
            var ops = new List<PendingOp>(Pending);
            Pending.Clear();
            try
            {
                foreach (PendingOp op in ops)
                {
                    try
                    {
                        op.Apply();
                    }
                    catch (Exception exception)
                    {
                        LogLine(LogLevelWarning,
                            $"ck2net: mod '{op.ModId}': pending {op.Label} '{op.Target}' failed to apply: {exception.GetType().Name}: {exception.Message}");
                    }
                }
            }
            catch (Exception exception)
            {
                LogLine(LogLevelWarning,
                    $"ck2net: pending registration apply failed: {exception.GetType().Name}: {exception.Message}");
            }
            finally
            {
                PendingScoreNames.Clear();
            }
        }

        /// <summary>Drops the rejected mod's queued operations and every state it still holds:
        /// queued bodies, content clause/defined_text states recorded in Bodies, pending score
        /// names and namespace claims.</summary>
        internal static void DiscardPending(string modId)
        {
            for (int index = 0; index < Pending.Count;)
            {
                PendingOp op = Pending[index];
                if (!string.Equals(op.ModId, modId, StringComparison.Ordinal))
                {
                    index++;
                    continue;
                }
                Pending.RemoveAt(index);
                try
                {
                    op.Discard();
                }
                catch
                {
                    // A discard path never rejects the rejection.
                }
            }

            var states = new List<nint>();
            foreach (KeyValuePair<nint, BodyOwner> pair in Bodies)
            {
                if (string.Equals(pair.Value.ModId, modId, StringComparison.Ordinal))
                    states.Add(pair.Key);
            }
            foreach (nint state in states)
            {
                Bodies.Remove(state);
                ReleaseState(state);
            }

            var names = new List<string>();
            foreach (KeyValuePair<string, NamespaceClaim> pair in Namespaces)
            {
                if (pair.Value.Pending &&
                    string.Equals(pair.Value.OwnerModId, modId, StringComparison.Ordinal))
                    names.Add(pair.Key);
            }
            foreach (string name in names)
            {
                NamespaceClaim claim = Namespaces[name];
                Namespaces.Remove(name);
                claim.Handle.Base = -1;
                claim.Handle.Accepted = false;
            }

            CustomModifierStore.DiscardMod(modId);
        }
    }
}
