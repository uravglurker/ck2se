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
        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static byte TriggerNone(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, bool>>(state)(FromPointer(character)) ? (byte)1 : (byte)0;
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static byte TriggerInt(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, int, bool>>(state)(FromPointer(character), (int)value) ? (byte)1 : (byte)0;
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static byte TriggerBool(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, bool, bool>>(state)(FromPointer(character), value != 0) ? (byte)1 : (byte)0;
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static byte TriggerString(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, string, bool>>(state)(FromPointer(character), ReadUtf8(value)) ? (byte)1 : (byte)0;
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static byte TriggerScope(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, Character, bool>>(state)(FromPointer(character), FromPointer(value)) ? (byte)1 : (byte)0;
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void EffectNone(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                Load<Action<Character>>(state)(FromPointer(character));
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void EffectInt(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                Load<Action<Character, int>>(state)(FromPointer(character), (int)value);
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void EffectBool(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                Load<Action<Character, bool>>(state)(FromPointer(character), value != 0);
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void EffectString(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                Load<Action<Character, string>>(state)(FromPointer(character), ReadUtf8(value));
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void EffectScope(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                Load<Action<Character, Character>>(state)(FromPointer(character), FromPointer(value));
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void ActionContextThunk(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                var context = new ActionContext(FromPointer(character), ReadUtf8(value));
                Load<Action<ActionContext>>(state)(context);
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
            }
            finally
            {
                ExitBody(previous);
            }
        }

        // The defined_text text callback: (character, state) -> NUL-terminated UTF-8 in a
        // thread-pinned buffer the native caller copies before the next callback on the thread.
        [ThreadStatic] private static GCHandle _definedTextTextPin;
        [ThreadStatic] private static bool _definedTextTextPinned;

        private static nint PinDefinedTextText(string answer)
        {
            if (_definedTextTextPinned)
            {
                _definedTextTextPin.Free();
                _definedTextTextPinned = false;
            }
            byte[] utf8 = Utf8Z(answer);
            _definedTextTextPin = GCHandle.Alloc(utf8, GCHandleType.Pinned);
            _definedTextTextPinned = true;
            return _definedTextTextPin.AddrOfPinnedObject();
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static nint DefinedTextText(nint character, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                string? answer = Load<Func<Character, string>>(state)(FromPointer(character));
                return PinDefinedTextText(answer ?? string.Empty);
            }
            catch (Exception exception)
            {
                ReportOnce(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        internal static nint DefinedTextTextBody() =>
            (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint>)&DefinedTextText;

        internal static nint TriggerBody(ValueKind kind) => kind switch
        {
            ValueKind.None => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&TriggerNone,
            ValueKind.Int => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&TriggerInt,
            ValueKind.Bool => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&TriggerBool,
            ValueKind.String => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&TriggerString,
            ValueKind.Scope => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&TriggerScope,
            _ => throw new ArgumentOutOfRangeException(nameof(kind)),
        };

        internal static nint EffectBody(ValueKind kind) => kind switch
        {
            ValueKind.None => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&EffectNone,
            ValueKind.Int => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&EffectInt,
            ValueKind.Bool => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&EffectBool,
            ValueKind.String => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&EffectString,
            ValueKind.Scope => (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&EffectScope,
            _ => throw new ArgumentOutOfRangeException(nameof(kind)),
        };

        // The one on_action body shape: (character, action name, state), void.
        internal static nint ActionBody() =>
            (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&ActionContextThunk;

        // A wrapper body receives one cached delegate to call the original engine slot; the
        // delegates are static fields, so every evaluation allocates nothing.
        private static readonly Func<bool> TriggerOriginal = CallOriginalTrigger;
        private static readonly Action EffectOriginal = CallOriginalEffect;

        private static bool CallOriginalTrigger() => Ck2NetRuntime.CallOriginalTriggerHost() != 0;

        private static void CallOriginalEffect() => Ck2NetRuntime.CallOriginalEffectHost();

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static byte TriggerWrapNone(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, Func<bool>, bool>>(state)(
                    FromPointer(character), TriggerOriginal) ? (byte)1 : (byte)0;
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void EffectWrapNone(nint character, nint value, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                Load<Action<Character, Action>>(state)(FromPointer(character), EffectOriginal);
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
            }
            finally
            {
                ExitBody(previous);
            }
        }

        internal static nint TriggerWrapBody() =>
            (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&TriggerWrapNone;

        internal static nint EffectWrapBody() =>
            (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, void>)&EffectWrapNone;

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static double ScoreValueNone(nint character, double input, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, double>>(state)(FromPointer(character));
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return double.NaN;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static double ScoreValueWrap(nint character, double input, nint state)
        {
            string? previous = EnterBody(state);
            try
            {
                return Load<Func<Character, double, double>>(state)(FromPointer(character), input);
            }
            catch (Exception exception)
            {
                Report(exception, state, character);
                return double.NaN;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        internal static nint ScoreValueBody() =>
            (nint)(delegate* unmanaged[Cdecl]<nint, double, nint, double>)&ScoreValueNone;

        internal static nint ScoreValueWrapBody() =>
            (nint)(delegate* unmanaged[Cdecl]<nint, double, nint, double>)&ScoreValueWrap;

        // The modifier provider body: (character, state, sink, sinkState) -> the number of
        // contributions delivered. The sink is called once per contribution with the modifier
        // definition name (UTF-8, nul-terminated) and the block's 191 built-in slots as the
        // engine's x1000 ints; both stay valid for that call only.
        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static int ModifierProvider(nint character, nint state, nint sink, nint sinkState)
        {
            int* milli = stackalloc int[ModifierBlock.SlotCount];
            string? previous = EnterBody(state);
            try
            {
                if (sink == 0)
                    return 0;
                IReadOnlyList<(string Name, ModifierBlock Block)>? contributions =
                    Load<Func<Character, IReadOnlyList<(string Name, ModifierBlock Block)>>>(state)(
                        FromPointer(character));
                if (contributions == null)
                    return 0;

                var deliver = (delegate* unmanaged[Cdecl]<nint, nint, nint, void>)sink;
                var slots = new Span<int>(milli, ModifierBlock.SlotCount);
                int delivered = 0;
                for (int index = 0; index < contributions.Count; index += 1)
                {
                    (string name, ModifierBlock block) = contributions[index];
                    if (string.IsNullOrEmpty(name) || block == null)
                    {
                        ReportModifierProviderRefusal(state);
                        continue;
                    }
                    block.CopyMilli(slots);
                    fixed (byte* nameUtf8 = Utf8Z(name))
                        deliver(sinkState, (nint)nameUtf8, (nint)milli);
                    delivered += 1;
                }
                return delivered;
            }
            catch (Exception exception)
            {
                // The recalculation calls the body once per character: one line per provider, not per character.
                ReportOnce(exception, state, character);
                return 0;
            }
            finally
            {
                ExitBody(previous);
            }
        }

        internal static nint ModifierProviderBody() =>
            (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, nint, int>)&ModifierProvider;
    }
}
