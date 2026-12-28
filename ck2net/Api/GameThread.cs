using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;

namespace Ck2Net.Api
{
    /// <summary>Raised when a game-thread job did not run before its timeout: the pump tick is not draining, the queue is full, or the host is shutting down.</summary>
    public sealed class GameThreadUnavailableException : Exception
    {
        public GameThreadUnavailableException(string message) : base(message)
        {
        }
    }

    /// <summary>Marshals a delegate to the pump thread: an opaque token crosses the ABI, the delegate stays managed and only its copied result comes back.</summary>
    internal static class GameThreadDispatcher
    {
        internal static readonly TimeSpan DefaultTimeout =
            TestTimeoutScale.Scale(TimeSpan.FromSeconds(5));

        private sealed class Pending
        {
            internal Pending(Func<object?> work, string? callerMod = null)
            {
                Work = work;
                CallerMod = callerMod;
            }

            internal Func<object?> Work { get; }

            internal string? CallerMod { get; }

            internal TaskCompletionSource<object?> Completion { get; } =
                new(TaskCreationOptions.RunContinuationsAsynchronously);
        }

        private static readonly object Gate = new();
        private static readonly Dictionary<ulong, Pending> Items = new();
        private static ulong _nextId = 1;
        private static int _pumpThreadId = -1;
        private static bool _attached;
        private static bool _closed;

        internal static bool IsGameThread
        {
            get
            {
                int pump = Volatile.Read(ref _pumpThreadId);
                return pump != -1 && pump == Environment.CurrentManagedThreadId;
            }
        }

        internal static unsafe void Attach()
        {
            lock (Gate)
            {
                if (Volatile.Read(ref _attached) || !Ck2NetRuntime.IsBound)
                    return;
                try
                {
                    delegate* unmanaged[Cdecl]<nint, void> thunk = &Execute;
                    Ck2NetRuntime.Host.SetGameThreadExecutor((nint)thunk);
                    Volatile.Write(ref _pumpThreadId, Environment.CurrentManagedThreadId);
                    Volatile.Write(ref _closed, false);
                    Volatile.Write(ref _attached, true);
                }
                catch (Exception)
                {
                    Volatile.Write(ref _attached, false);
                }
            }
        }

        private static unsafe int QueueToken(nint token) =>
            Ck2NetRuntime.Host.QueueGameThreadWork(token);

        private static unsafe void ClearExecutor() =>
            Ck2NetRuntime.Host.SetGameThreadExecutor(0);

        internal static void Shutdown()
        {
            lock (Gate)
            {
                Volatile.Write(ref _closed, true);
                Volatile.Write(ref _attached, false);
                Volatile.Write(ref _pumpThreadId, -1);
                foreach (Pending pending in Items.Values)
                    pending.Completion.TrySetException(
                        new GameThreadUnavailableException("the ck2net host is shutting down"));
                Items.Clear();
            }
            if (Ck2NetRuntime.IsBound)
            {
                try
                {
                    ClearExecutor();
                }
                catch (Exception)
                {
                }
            }
        }

        [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
        private static void Execute(nint token)
        {
            try
            {
                ulong id = unchecked((ulong)token);
                Pending? pending;
                lock (Gate)
                {
                    if (!Items.Remove(id, out pending))
                        return;
                }

                Volatile.Write(ref _pumpThreadId, Environment.CurrentManagedThreadId);
                object? result;
                string? previousMod = Ck2NetRuntime.EnterCallerMod(pending.CallerMod);
                try
                {
                    result = pending.Work();
                }
                catch (Exception exception)
                {
                    pending.Completion.TrySetException(exception);
                    return;
                }
                finally
                {
                    Ck2NetRuntime.ExitCallerMod(previousMod);
                }
                pending.Completion.TrySetResult(result);
            }
            catch (Exception)
            {
            }
        }

        /// <summary>Queues work for the next pump tick without running it inline on the game thread. Returns false when dispatch is not attached, shutting down or the queue is full.</summary>
        internal static bool Post(Action work)
        {
            ArgumentNullException.ThrowIfNull(work);
            if (Volatile.Read(ref _closed) || !Volatile.Read(ref _attached) || !Ck2NetRuntime.IsBound)
                return false;
            var pending = new Pending(() =>
            {
                work();
                return null;
            });
            ulong id;
            lock (Gate)
            {
                if (Volatile.Read(ref _closed))
                    return false;
                id = _nextId++;
                if (_nextId == 0)
                    _nextId = 1;
                Items[id] = pending;
            }
            if (QueueToken(unchecked((nint)id)) == 0)
            {
                lock (Gate)
                    Items.Remove(id);
                return false;
            }
            return true;
        }

        internal static async Task<T> Run<T>(Func<T> work, TimeSpan? timeout,
            CancellationToken cancellationToken, string? callerMod = null)
        {
            ArgumentNullException.ThrowIfNull(work);
            if (Volatile.Read(ref _closed))
                throw new GameThreadUnavailableException("the ck2net host is shutting down");
            if (IsGameThread)
            {
                string? previousMod = Ck2NetRuntime.EnterCallerMod(callerMod);
                try
                {
                    return work();
                }
                finally
                {
                    Ck2NetRuntime.ExitCallerMod(previousMod);
                }
            }
            cancellationToken.ThrowIfCancellationRequested();
            if (!Volatile.Read(ref _attached) || !Ck2NetRuntime.IsBound)
                throw new GameThreadUnavailableException("game-thread dispatch is not attached");

            TimeSpan wait = timeout ?? DefaultTimeout;
            if (wait <= TimeSpan.Zero)
                throw new ArgumentOutOfRangeException(nameof(timeout));

            var pending = new Pending(() => work(), callerMod);
            ulong id;
            lock (Gate)
            {
                if (Volatile.Read(ref _closed))
                    throw new GameThreadUnavailableException("the ck2net host is shutting down");
                id = _nextId++;
                if (_nextId == 0)
                    _nextId = 1;
                Items[id] = pending;
            }

            if (QueueToken(unchecked((nint)id)) == 0)
            {
                lock (Gate)
                    Items.Remove(id);
                throw new GameThreadUnavailableException("the game-thread work queue is full");
            }

            using var timeoutSource = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
            timeoutSource.CancelAfter(wait);
            try
            {
                object? result = await pending.Completion.Task.WaitAsync(timeoutSource.Token)
                    .ConfigureAwait(false);
                return (T)result!;
            }
            catch (OperationCanceledException) when (!cancellationToken.IsCancellationRequested)
            {
                throw new GameThreadUnavailableException(
                    $"the game thread did not run the request within {wait.TotalSeconds:0.###} s");
            }
            finally
            {
                lock (Gate)
                    Items.Remove(id);
            }
        }
    }
}
