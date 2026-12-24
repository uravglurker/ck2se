namespace Ck2Net.Api
{
    /// <summary>The native clean-exit control's status byte (ck2net/gen/abi.csv word 190).</summary>
    /// <remarks>Op 0 arm: 0 armed, 1 already armed, 2 phase unknown, 3 exit signal unavailable. Op 1 commit: 0 pushed SDL_QUIT, 4 not armed, 5 push failed or faulted. 6 invalid request.</remarks>
    internal enum QuitGameStatus : byte
    {
        Armed = 0,
        AlreadyArmed = 1,
        PhaseUnknown = 2,
        SignalUnavailable = 3,
        Pushed = 0,
        NotArmed = 4,
        PushFailed = 5,
        Invalid = 6,
    }

    /// <summary>The native return-to-menu request's status byte (ck2net/gen/abi.csv word 191).</summary>
    /// <remarks>0 requested, 1 launcher, 2 mainMenu, 3 phase unknown, 4 engine unavailable or faulted.</remarks>
    internal enum ReturnToMenuStatus : byte
    {
        Requested = 0,
        Launcher = 1,
        MainMenu = 2,
        PhaseUnknown = 3,
        Unavailable = 4,
    }

    internal static unsafe partial class Ck2NetRuntime
    {
        internal const int QuitGameArm = 0;
        internal const int QuitGameCommit = 1;

        /// <summary>Calls ABI word QuitGame (190) on the game thread: op 0 arms a clean exit, op 1 pushes the engine's SDL_QUIT event.</summary>
        internal static QuitGameStatus QuitGame(int op)
        {
            if (!_bound || _table.QuitGame == null)
                return QuitGameStatus.SignalUnavailable;

            byte status = _table.QuitGame(op);
            return status <= (byte)QuitGameStatus.Invalid ? (QuitGameStatus)status : QuitGameStatus.Invalid;
        }

        /// <summary>Calls ABI word ReturnToMenu (191) on the game thread: requests the engine's own quit-to-menu transition.</summary>
        internal static ReturnToMenuStatus ReturnToMenu()
        {
            if (!_bound || _table.ReturnToMenu == null)
                return ReturnToMenuStatus.Unavailable;

            byte status = _table.ReturnToMenu();
            return status <= (byte)ReturnToMenuStatus.Unavailable
                ? (ReturnToMenuStatus)status
                : ReturnToMenuStatus.Unavailable;
        }
    }
}
