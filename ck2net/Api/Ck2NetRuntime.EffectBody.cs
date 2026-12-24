using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    internal static unsafe partial class Ck2NetRuntime
    {
        [StructLayout(LayoutKind.Sequential)]
        internal struct EffectStatementSpecNative
        {
            public int Kind;
            public int Children;
            public nint Body;
            public nint State;
            public nint TextKey;
        }

        /// <summary>The managed statement tree flattened for the host: pre-order nodes with direct child counts.</summary>
        internal sealed class EffectStatementPlan
        {
            private readonly EffectStatementSpecNative[] _specs;
            private readonly List<nint> _states = new List<nint>();
            private readonly List<(nint State, string Slot)> _slots = new List<(nint State, string Slot)>();
            private readonly List<nint> _keys = new List<nint>();

            private EffectStatementPlan(EffectStatementSpecNative[] specs, int topLevelCount,
                List<nint> states, List<(nint State, string Slot)> slots, List<nint> keys)
            {
                _specs = specs;
                TopLevelCount = topLevelCount;
                _states = states;
                _slots = slots;
                _keys = keys;
            }

            public int Count => _specs.Length;

            public int TopLevelCount { get; }

            public static EffectStatementPlan Compile(Action<EffectBody> build, string slotPrefix)
            {
                var root = new global::Ck2Net.Api.EffectBody();
                build(root);
                var specs = new List<EffectStatementSpecNative>();
                var states = new List<nint>();
                var slots = new List<(nint State, string Slot)>();
                var keys = new List<nint>();
                int statement = 0;
                try
                {
                    Append(root.Statements, specs, states, slots, keys, slotPrefix, ref statement);
                }
                catch
                {
                    foreach (nint state in states)
                        ReleaseState(state);
                    foreach (nint key in keys)
                        Marshal.FreeCoTaskMem(key);
                    throw;
                }
                return new EffectStatementPlan(specs.ToArray(), root.Statements.Count, states, slots,
                    keys);
            }

            private static void Append(
                IReadOnlyList<global::Ck2Net.Api.EffectBody.Statement> statements,
                List<EffectStatementSpecNative> specs, List<nint> states,
                List<(nint State, string Slot)> slots, List<nint> keys,
                string slotPrefix, ref int statement)
            {
                for (int index = 0; index < statements.Count; ++index)
                {
                    global::Ck2Net.Api.EffectBody.Statement node = statements[index];
                    int specIndex = specs.Count;
                    specs.Add(default);
                    if (node.Kind == global::Ck2Net.Api.EffectBody.StatementKind.Body)
                    {
                        statement += 1;
                        nint state = Store(node.Body!);
                        states.Add(state);
                        slots.Add((state, $"{slotPrefix} statement {statement}"));
                        specs[specIndex] = new EffectStatementSpecNative
                        {
                            Kind = (int)node.Kind,
                            Children = 0,
                            Body = EffectBody(ValueKind.None),
                            State = state,
                            TextKey = 0,
                        };
                        continue;
                    }

                    nint key = 0;
                    if (node.Kind == global::Ck2Net.Api.EffectBody.StatementKind.Custom)
                    {
                        key = Marshal.StringToCoTaskMemUTF8(node.TextKey!);
                        keys.Add(key);
                    }
                    specs[specIndex] = new EffectStatementSpecNative
                    {
                        Kind = (int)node.Kind,
                        Children = node.Children.Count,
                        Body = 0,
                        State = 0,
                        TextKey = key,
                    };
                    Append(node.Children, specs, states, slots, keys, slotPrefix, ref statement);
                }
            }

            public byte Send(string name, int optionIndex)
            {
                if (_specs.Length == 0)
                    return 1;
                fixed (byte* nameUtf8 = Utf8Z(name))
                fixed (EffectStatementSpecNative* specs = _specs)
                    return Host.SetEffectStatements((nint)nameUtf8, optionIndex, (nint)specs, _specs.Length);
            }

            public void FreeKeys()
            {
                foreach (nint key in _keys)
                    Marshal.FreeCoTaskMem(key);
                _keys.Clear();
            }

            public void ReleaseStates()
            {
                foreach (nint state in _states)
                    ReleaseState(state);
                _states.Clear();
            }

            public void RecordSlots(string kind, string name)
            {
                foreach ((nint state, string slot) in _slots)
                    RecordSlot(state, kind, name, slot);
            }
        }

        internal static bool SendEffectStatements(string name, int optionIndex,
            EffectStatementPlan plan, string kind, string slotPrefix)
        {
            if (plan.Send(name, optionIndex) == 0)
            {
                plan.ReleaseStates();
                LogLine(1, $"ck2net: mod '{CurrentModId}': {kind} '{name}' {slotPrefix} could not be set - the statements did not register");
                return false;
            }
            plan.RecordSlots(kind, name);
            return true;
        }
    }
}
