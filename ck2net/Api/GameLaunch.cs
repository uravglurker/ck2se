namespace Ck2Net.Api
{
    /// <summary>The native launcher Play call's status byte (ck2net/gen/abi.csv word 166).</summary>
    /// <remarks>0 accepted (Play invoked), 1 already past the launcher (mainMenu or inGame), 2 phase unknown, 3 launcher already exiting or launch already accepted, 4 launch unavailable.</remarks>
    internal enum LauncherPlayStatus : byte
    {
        Accepted = 0,
        PastLauncher = 1,
        PhaseUnknown = 2,
        AlreadyLeaving = 3,
        Unavailable = 4,
    }

    /// <summary>One copied result of the game-thread Play call: plain status byte only.</summary>
    internal readonly struct LauncherPlayResult
    {
        internal LauncherPlayResult(LauncherPlayStatus status)
        {
            Status = status;
        }

        internal LauncherPlayStatus Status { get; }
    }

    internal static unsafe partial class Ck2NetRuntime
    {
        /// <summary>Calls ABI word LauncherPlay (166). Run it on the game thread; the Play callback touches the launcher UI there.</summary>
        internal static LauncherPlayResult LaunchGame()
        {
            if (!_bound || _table.LauncherPlay == null)
                return new LauncherPlayResult(LauncherPlayStatus.Unavailable);

            byte status = _table.LauncherPlay();
            LauncherPlayStatus parsed = status <= (byte)LauncherPlayStatus.Unavailable
                ? (LauncherPlayStatus)status
                : LauncherPlayStatus.Unavailable;
            return new LauncherPlayResult(parsed);
        }
    }
}
