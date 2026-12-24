using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>Harness-only proof of Ck2NetClause: everything here answers Ck2NetHost_VerifyClause.</summary>
    public static unsafe class ClauseSelfTest
    {
        private const int ShapeTrigger = 1;
        private const int ShapeEffect = 2;
        private const int ApiVersion = 3;

        // The mirror of Ck2NetClauseInit in ck2net_clause.h, field for field. 88 bytes.
        [StructLayout(LayoutKind.Sequential)]
        private struct Init
        {
            public int Shape;
            public int ValueKind;
            public nint Body;
            public nint State;
            public nint ReleaseState;
            public nint Value;
            public nint ModId;
            public nint Key;
            public nint CtorArg0;
            public nint CtorArg1;
            public nint CtorArg2;
            public nint ValueToken;
        }

        [StructLayout(LayoutKind.Sequential)]
        private struct Attribution
        {
            public nint ModId;
            public nint Key;
            public nint Scope;
        }

        // The mirror of Ck2NetClauseApi in ck2net_clause.h, field for field.
        [StructLayout(LayoutKind.Sequential)]
        private struct Api
        {
            public int Version;
            public nint Engine;
            public delegate* unmanaged[Cdecl]<Init*, void*, void*> Create;
            public delegate* unmanaged[Cdecl]<void*, int, void*> Destroy;
            public delegate* unmanaged[Cdecl]<void*, void*, byte> Evaluate;
            public delegate* unmanaged[Cdecl]<void*, void*, void> Execute;
            public delegate* unmanaged[Cdecl]<void*, int> Release;
            public delegate* unmanaged[Cdecl]<int> Shutdown;
            public delegate* unmanaged[Cdecl]<Attribution*> Current;
            public delegate* unmanaged[Cdecl]<int> LiveCount;
            public delegate* unmanaged[Cdecl]<int> AllocationCount;
            public delegate* unmanaged[Cdecl]<int> FreeCount;
            public delegate* unmanaged[Cdecl]<int> BaseDestructionCount;
            public delegate* unmanaged[Cdecl]<int> UseAfterDestroyCount;
        }

        private static nint _apiPointer;
        private static readonly HashSet<nint> Handles = new HashSet<nint>();

        private static int _releases;
        private static int _triggerCalls;
        private static int _effectCalls;
        private static int _throwCalls;
        private static int _lastScopeId;
        private static string _loggedModId = string.Empty;
        private static string _loggedKey = string.Empty;
        private static int _loggedScope;

        /// <summary>Returns 0 when every clause check passed, 1 otherwise.</summary>
        [UnmanagedCallersOnly(EntryPoint = "Ck2NetHost_VerifyClause", CallConvs = new[] { typeof(CallConvCdecl) })]
        public static int Ck2NetHost_VerifyClause(nint apiPointer, nint parentRunner)
        {
            try
            {
                Run(apiPointer, parentRunner);
                Log(0, "ck2net: clause harness passed");
                return 0;
            }
            catch (Exception exception)
            {
                Log(2, $"ck2net: clause harness failed: {exception.GetType().Name}: {exception.Message}");
                return 1;
            }
        }

        private static void Run(nint apiPointer, nint parentRunner)
        {
            if (apiPointer == 0)
                throw new InvalidOperationException("no clause api");

            Api* api = (Api*)apiPointer;
            if (api->Version != ApiVersion)
                throw new InvalidOperationException($"clause api version {api->Version}, expected {ApiVersion}");
            if (api->Engine == 0 || api->Create == null || api->Destroy == null || api->Evaluate == null ||
                api->Execute == null || api->Release == null || api->Shutdown == null ||
                api->Current == null || parentRunner == 0)
                throw new InvalidOperationException("the clause api is incomplete");
            if (sizeof(Init) != 88)
                throw new InvalidOperationException($"Init is {sizeof(Init)} bytes, the native struct is 88");
            if (sizeof(Api) != 112)
                throw new InvalidOperationException($"Api is {sizeof(Api)} bytes, the native struct is 112");

            _apiPointer = apiPointer;
            Log(0, $"ck2net: clause api v{api->Version}, engine {api->Engine:x}");

            byte[] contextBytes = new byte[0x100];
            GCHandle pin = GCHandle.Alloc(contextBytes, GCHandleType.Pinned);
            try
            {
                RunChecks(api, (void*)pin.AddrOfPinnedObject(), parentRunner);
            }
            finally
            {
                pin.Free();
            }
        }

        private static void RunChecks(Api* api, void* context, nint parentRunner)
        {
            // 1. A trigger clause, evaluated through slot 6.
            var triggerBody = new Func<Character, bool>(me =>
            {
                ++_triggerCalls;
                _lastScopeId = me.Id;
                return true;
            });

            nint state = Store(triggerBody);
            nint clause = Create(api, ShapeTrigger, Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None),
                state, "boredom", "boredom_is_bored");
            Check(clause != 0, "the trigger clause was refused");
            CheckDescribeEmpty(clause, 12, "trigger");

            byte result = api->Evaluate((void*)clause, context);
            Check(result == 1, $"slot 6 answered {result}, expected 1");
            Check(_triggerCalls == 1, $"the managed body ran {_triggerCalls} time(s), expected 1");
            Check(_lastScopeId == 4242, $"the body saw scope id {_lastScopeId}, expected 4242");
            Check(api->Current()->ModId == 0, "the attribution outlived the body call");
            Log(0, "[clause] slot 6 -> 1, managed body ran, scope id 4242");

            api->Destroy((void*)clause, 1);
            Check(!Handles.Contains(state), "slot 0 did not release the GCHandle");
            Check(_releases == 1, $"the release callback ran {_releases} time(s), expected 1");
            Check(api->LiveCount() == 0, $"one clause was destroyed, live count is {api->LiveCount()}");
            Log(0, "[clause] slot 0 (flag 1): handle released, base destructor chained");

            // 2. The use-after-destroy tripwire: a destroyed clause is refused, not called.
            nint staleState = Store(triggerBody);
            nint stale = Create(api, ShapeTrigger, Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None),
                staleState, "boredom", "boredom_stale");
            Check(stale != 0, "the stale fixture was refused");
            api->Destroy((void*)stale, 1);
            int tripsBefore = api->UseAfterDestroyCount();
            int callsBefore = _triggerCalls;
            byte staleResult = api->Evaluate((void*)stale, context);
            Check(staleResult == 0, $"a destroyed clause evaluated to {staleResult}");
            Check(_triggerCalls == callsBefore, "a destroyed clause ran its managed body");
            Check(api->UseAfterDestroyCount() > tripsBefore, "the use-after-destroy tripwire did not fire");
            Log(0, "[clause] destroyed clause refused: tripwire fired, no body call");

            nint twiceState = Store(triggerBody);
            nint twice = Create(api, ShapeTrigger, Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None),
                twiceState, "boredom", "boredom_twice");
            Check(twice != 0, "the double-destroy fixture was refused");
            int freesBefore = api->FreeCount();
            api->Destroy((void*)twice, 1);
            api->Destroy((void*)twice, 1);
            Check(api->FreeCount() == freesBefore + 1, $"the second destroy freed again ({api->FreeCount()} frees)");
            Log(0, "[clause] second destroy on the same pointer refused: one free only");

            nint noFreeState = Store(triggerBody);
            nint noFree = Create(api, ShapeTrigger, Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None),
                noFreeState, "boredom", "boredom_no_free");
            Check(noFree != 0, "the flag-0 fixture was refused");
            int noFreeFrees = api->FreeCount();
            int noFreeDestructions = api->BaseDestructionCount();
            api->Destroy((void*)noFree, 0);
            Check(api->FreeCount() == noFreeFrees, "flag 0 freed the clause");
            Check(api->BaseDestructionCount() == noFreeDestructions + 1,
                "flag 0 did not run the engine base destructor");
            Check(!Handles.Contains(noFreeState), "flag 0 did not release the GCHandle");
            Check(api->Evaluate((void*)noFree, context) == 0, "a flag-0 destroyed clause still ran");
            Check(api->Release((void*)noFree) == 0, "the flag-0 storage could not be released");
            Check(api->FreeCount() == noFreeFrees + 1, "releasing the flag-0 storage did not free once");
            Log(0, "[clause] slot 0 (flag 0): destructor ran, storage survived, then released once");

            var effectBody = new Action<Character>(_ => { ++_effectCalls; });
            nint effectState = Store(effectBody);
            nint effect = Create(api, ShapeEffect, Ck2NetRuntime.EffectBody(Ck2NetRuntime.ValueKind.None),
                effectState, "boredom", "boredom_become_bored");
            Check(effect != 0, "the effect clause was refused");
            CheckDescribeEmpty(effect, 8, "effect");

            var walker = (delegate* unmanaged[Cdecl]<void*, void*, int>)parentRunner;
            int executed = walker((void*)effect, context);
            Check(executed == 1, $"the parent block's slot 12 walker executed {executed} child clause(s)");
            Check(_effectCalls == 1, $"the effect body ran {_effectCalls} time(s), expected 1");
            Check(!Handles.Contains(effectState), "the parent block's slot 0 did not release the GCHandle");
            Check(api->LiveCount() == 0, $"the parent block left {api->LiveCount()} clause(s) live");
            Log(0, "[clause] parent block slot 12 -> child slot 12 -> effect body ran; parent slot 0 freed it");

            // 4. Create and destroy in a loop: memory must balance, nothing may leak.
            for (int index = 0; index < 2048; ++index)
            {
                nint loopState = Store(triggerBody);
                nint looped = Create(api, ShapeTrigger,
                    Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None), loopState, "boredom", "boredom_loop");
                Check(looped != 0, $"loop iteration {index}: the clause was refused");
                Check(api->Evaluate((void*)looped, context) == 1, $"loop iteration {index}: slot 6 answered false");
                api->Destroy((void*)looped, 1);
                Check(!Handles.Contains(loopState), $"loop iteration {index}: the GCHandle leaked");
            }

            Check(api->LiveCount() == 0, $"{api->LiveCount()} clause(s) still live after the loop");
            Check(api->AllocationCount() == api->FreeCount(),
                $"allocations {api->AllocationCount()} vs frees {api->FreeCount()}");
            Log(0, $"[clause] 2048 create/evaluate/destroy cycles: {api->AllocationCount()} allocations, " +
                   $"{api->FreeCount()} frees, {api->BaseDestructionCount()} base destructions, {api->LiveCount()} live");

            (nint collectibleState, WeakReference closure) = MakeCollectibleBody();
            nint collectible = Create(api, ShapeTrigger,
                Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None), collectibleState, "boredom", "boredom_collect");
            Check(collectible != 0, "the collectible fixture was refused");
            Collect();
            Check(closure.IsAlive, "the GCHandle did not root the delegate");
            api->Destroy((void*)collectible, 1);
            Collect();
            Check(!closure.IsAlive, "the GCHandle still roots the delegate after slot 0");
            Log(0, "[clause] handle release proven by collection: the body died with the clause");

            // 5. A body that throws, caught by the thunk, logged with mod id, key and scope.
            var throwing = new Func<Character, bool>(_ => throw new InvalidOperationException("boredom body threw"));
            nint throwState = Store(throwing);
            nint throwingClause = Create(api, ShapeTrigger,
                (nint)(delegate* unmanaged[Cdecl]<nint, nint, nint, byte>)&FailingBody,
                throwState, "boredom", "boredom_throws");
            Check(throwingClause != 0, "the throwing fixture was refused");

            byte threw = api->Evaluate((void*)throwingClause, context);
            Check(threw == 0, $"a throwing trigger answered {threw}, expected 0");
            Check(_throwCalls == 1, $"the throwing body ran {_throwCalls} time(s), expected 1");
            Check(_loggedModId == "boredom", $"the failure line carried mod '{_loggedModId}'");
            Check(_loggedKey == "boredom_throws", $"the failure line carried key '{_loggedKey}'");
            Check(_loggedScope == 4242, $"the failure line carried scope {_loggedScope}");
            Log(0, "[clause] throwing body: caught, answered false, line carries mod, key and scope");

            byte again = api->Evaluate((void*)throwingClause, context);
            Check(again == 0 && _throwCalls == 2, "the clause did not survive the first throw");
            Check(api->LiveCount() == 1, $"the clause did not survive: live count {api->LiveCount()}");
            api->Destroy((void*)throwingClause, 1);
            Check(!Handles.Contains(throwState), "the throwing clause's handle was not released");
            Log(0, "[clause] throwing clause survived a second call, then destroyed cleanly");

            nint apiThrowState = Store(throwing);
            nint apiThrowClause = Create(api, ShapeTrigger,
                Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None), apiThrowState, "boredom", "boredom_throws_api");
            Check(apiThrowClause != 0, "the Api-thunk fixture was refused");
            Check(api->Evaluate((void*)apiThrowClause, context) == 0, "the Api thunk did not contain the throw");
            api->Destroy((void*)apiThrowClause, 1);
            Check(!Handles.Contains(apiThrowState), "the Api-thunk clause's handle was not released");

            Check(api->LiveCount() == 0, $"{api->LiveCount()} clause(s) live at the end");
            Check(api->AllocationCount() == api->FreeCount(),
                $"allocations {api->AllocationCount()} vs frees {api->FreeCount()} at the end");

            // 7. Shutdown is an assertion, not a comment: it refuses while a clause lives.
            nint lastState = Store(triggerBody);
            nint last = Create(api, ShapeTrigger, Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None),
                lastState, "boredom", "boredom_last");
            Check(last != 0, "the shutdown fixture was refused");
            Check(api->Shutdown() != 0, "shutdown proceeded with a live clause");
            api->Destroy((void*)last, 1);
            Check(api->Shutdown() == 0, "shutdown refused after every clause was destroyed");
            Check(api->Shutdown() == 0, "a second shutdown was not idempotent");
            nint afterState = Store(triggerBody);
            nint after = Create(api, ShapeTrigger, Ck2NetRuntime.TriggerBody(Ck2NetRuntime.ValueKind.None),
                afterState, "boredom", "boredom_after");
            Check(after == 0, "a clause was created after shutdown");
            GCHandle.FromIntPtr(afterState).Free();
            Handles.Remove(afterState);
            Log(0, "[clause] shutdown refused with a live clause, then closed the module");
        }

        /// <summary>A managed thunk that catches and can name what failed: the shape the Api's Report uses.</summary>
        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static byte FailingBody(nint character, nint value, nint state)
        {
            try
            {
                var body = (Func<Character, bool>)GCHandle.FromIntPtr(state).Target!;
                return body(Ck2NetRuntime.FromPointer(character)) ? (byte)1 : (byte)0;
            }
            catch (Exception exception)
            {
                ++_throwCalls;

                Api* api = (Api*)_apiPointer;
                string modId = "?";
                string key = "?";
                int scopeId = 0;
                Attribution* current = api->Current();
                if (current != null)
                {
                    if (current->ModId != 0)
                        modId = Marshal.PtrToStringUTF8(current->ModId) ?? "?";
                    if (current->Key != 0)
                        key = Marshal.PtrToStringUTF8(current->Key) ?? "?";
                    scopeId = Ck2NetRuntime.FromPointer(current->Scope).Id;
                }

                _loggedModId = modId;
                _loggedKey = key;
                _loggedScope = scopeId;

                Log(2, $"ck2net: body failed: mod={modId} key={key} scope={scopeId}: " +
                       $"{exception.GetType().Name}: {exception.Message}");
                return 0;
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void ReleaseState(nint state)
        {
            if (Handles.Remove(state))
                ++_releases;
            try
            {
                GCHandle.FromIntPtr(state).Free();
            }
            catch (Exception)
            {
                // A state token that is not a GCHandle was never ours to free.
            }
        }

        private static nint Store(Delegate body)
        {
            nint state = Ck2NetRuntime.Store(body);
            Handles.Add(state);
            return state;
        }

        /// <summary>A body nothing else references, so a weak reference to its closure proves the GCHandle was released: while the handle lives it roots the delegate and the closure.</summary>
        [MethodImpl(MethodImplOptions.NoInlining)]
        private static (nint State, WeakReference Closure) MakeCollectibleBody()
        {
            var closure = new CollectibleBody();
            var body = new Func<Character, bool>(closure.Run);
            nint state = Store(body);
            return (state, new WeakReference(closure));
        }

        private sealed class CollectibleBody
        {
            public bool Run(Character me) => me.IsValid;
        }

        /// <summary>A managed clause describes no line of its own: the describe slot writes an empty
        /// MSVC std::string (no "ck2net.clause" placeholder); a condition line is an engine
        /// custom_tooltip wrapper.</summary>
        private static void CheckDescribeEmpty(nint clause, int slot, string kind)
        {
            void** vtable = *(void***)clause;
            if (vtable == null || vtable[slot] == null)
                throw new InvalidOperationException($"the {kind} clause has no describe slot {slot}");
            byte[] buffer = new byte[0x20];
            fixed (byte* text = buffer)
            {
                var describe = (delegate* unmanaged[Cdecl]<void*, void*, void*, void*>)vtable[slot];
                describe((void*)clause, text, null);
                ulong size = BitConverter.ToUInt64(buffer, 0x10);
                ulong capacity = BitConverter.ToUInt64(buffer, 0x18);
                Check(buffer[0] == 0 && size == 0 && capacity == 0x0f,
                    $"the {kind} clause described {size} byte(s) instead of nothing (first byte {buffer[0]}, capacity {capacity})");
            }
            Log(0, $"[clause] {kind} describe slot {slot} writes an empty line");
        }

        private static nint Create(Api* api, int shape, nint body, nint state, string modId, string key)
        {
            nint modIdUtf8 = Marshal.StringToCoTaskMemUTF8(modId);
            nint keyUtf8 = Marshal.StringToCoTaskMemUTF8(key);
            try
            {
                var init = new Init
                {
                    Shape = shape,
                    Body = body,
                    State = state,
                    ReleaseState = (nint)(delegate* unmanaged[Cdecl]<nint, void>)&ReleaseState,
                    Value = 0,
                    ModId = modIdUtf8,
                    Key = keyUtf8,
                };
                return (nint)api->Create(&init, (void*)api->Engine);
            }
            finally
            {
                Marshal.FreeCoTaskMem(modIdUtf8);
                Marshal.FreeCoTaskMem(keyUtf8);
            }
        }

        private static void Collect()
        {
            GC.Collect();
            GC.WaitForPendingFinalizers();
            GC.Collect();
        }

        private static void Check(bool condition, string message)
        {
            if (!condition)
                throw new InvalidOperationException(message);
        }

        private static void Log(int level, string text)
        {
            try
            {
                var host = Ck2NetRuntime.Host;
                if (host.Log == null)
                    return;
                byte[] utf8 = Encoding.UTF8.GetBytes(text);
                fixed (byte* pointer = utf8)
                    host.Log(level, pointer, utf8.Length);
            }
            catch (Exception)
            {
                // A failure while reporting must not cross the native boundary either.
            }
        }
    }
}
