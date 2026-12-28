using System;
using System.Threading;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/quit: arms a clean engine exit on the game thread, answers 200, then pushes SDL_QUIT after the reply is written.</summary>
    internal static class GameQuitEndpoint
    {
        private sealed class GameQuitReply
        {
            public bool Ok { get; set; }

            public string Phase { get; set; } = "unknown";

            public string Quit { get; set; } = "requested";
        }

        private sealed class ArmResult
        {
            internal ArmResult(QuitGameStatus status, GameStatusSnapshot snapshot)
            {
                Status = status;
                Snapshot = snapshot;
            }

            internal QuitGameStatus Status { get; }

            internal GameStatusSnapshot Snapshot { get; }
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            ArmResult arm = await request
                .OnGameThread(() =>
                {
                    QuitGameStatus status = Ck2NetRuntime.QuitGame(Ck2NetRuntime.QuitGameArm);
                    GameStatusSnapshot snapshot =
                        status == QuitGameStatus.Armed || status == QuitGameStatus.AlreadyArmed
                            ? Ck2NetRuntime.ReadGameStatus()
                            : GameStatusSnapshot.Unknown;
                    return new ArmResult(status, snapshot);
                })
                .ConfigureAwait(false);
            switch (arm.Status)
            {
                case QuitGameStatus.Armed:
                case QuitGameStatus.AlreadyArmed:
                    return HttpResult.Ok(new GameQuitReply
                    {
                        Ok = true,
                        Phase = PhaseName(arm.Snapshot.Phase),
                        Quit = "requested",
                    }).WithAfterWrite(CommitAsync);
                case QuitGameStatus.PhaseUnknown:
                    return HttpResult.Unavailable(
                        "the game state is unavailable: the phase could not be read");
                case QuitGameStatus.SignalUnavailable:
                    return HttpResult.Unavailable(
                        "the clean exit path is unavailable: the engine's SDL_PushEvent did not resolve");
                default:
                    return HttpResult.Error("game quit returned an unknown status");
            }
        }

        // Runs after the 200 was written and completed: the commit is a game-thread job, so the
        // pump tick that pushes SDL_QUIT cannot run before the response is out.
        private static async Task CommitAsync()
        {
            try
            {
                await GameThreadDispatcher.Run(
                        () => Ck2NetRuntime.QuitGame(Ck2NetRuntime.QuitGameCommit),
                        TimeSpan.FromSeconds(5), CancellationToken.None)
                    .ConfigureAwait(false);
            }
            catch (Exception)
            {
                // The response is already sent; the native side logged a refused or stalled commit.
            }
        }

        private static string PhaseName(GamePhase phase) => phase switch
        {
            GamePhase.Launcher => "launcher",
            GamePhase.MainMenu => "mainMenu",
            GamePhase.InGame => "inGame",
            _ => "unknown",
        };
    }

    /// <summary>POST /game/return-to-menu: requests the engine's own quit-to-menu transition and waits for mainMenu.</summary>
    internal static class GameReturnToMenuEndpoint
    {
        // The engine tears the session down on the next idler frame and builds a fresh main-menu
        // frontend; the deadline matches POST /game/load's launch wait.
        private const int TransitionWaitSeconds = 20;
        private static readonly TimeSpan TransitionWait =
            TestTimeoutScale.Scale(TimeSpan.FromSeconds(TransitionWaitSeconds));
        private static readonly TimeSpan PollInterval = TimeSpan.FromMilliseconds(15);

        private sealed class ReturnReply
        {
            public bool Ok { get; set; }

            public string Phase { get; set; } = "mainMenu";
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            ReturnToMenuStatus status = await request
                .OnGameThread(() => Ck2NetRuntime.ReturnToMenu())
                .ConfigureAwait(false);
            switch (status)
            {
                case ReturnToMenuStatus.Requested:
                    break;
                case ReturnToMenuStatus.Launcher:
                    return HttpResult.Conflict(
                        "the game is not in a loaded session (phase: launcher)");
                case ReturnToMenuStatus.MainMenu:
                    return HttpResult.Conflict(
                        "the game is not in a loaded session (phase: mainMenu)");
                case ReturnToMenuStatus.PhaseUnknown:
                    return HttpResult.Unavailable(
                        "the game state is unavailable: the phase could not be read");
                case ReturnToMenuStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the return-to-menu path is unavailable: the engine's quit-to-menu entry did not resolve or faulted");
                default:
                    return HttpResult.Error("game return-to-menu returned an unknown status");
            }

            long deadline = Environment.TickCount64 + (long)TransitionWait.TotalMilliseconds;
            while (true)
            {
                GameStatusSnapshot snapshot;
                try
                {
                    // Publishes each poll read, so the mainMenu snapshot that lets the route
                    // answer 200 is already the fallback for an immediate GET /game/status
                    // stalled by the session teardown and frontend rebuild.
                    snapshot = await request
                        .OnGameThread(GameStatusEndpoint.ReadAndPublishOnGameThread,
                            TestTimeoutScale.Scale(TimeSpan.FromMilliseconds(250)))
                        .ConfigureAwait(false);
                }
                catch (GameThreadUnavailableException)
                {
                    // A slow teardown frame can miss one 250 ms read; keep polling until the deadline.
                    if (Environment.TickCount64 >= deadline)
                        return HttpResult.Unavailable(
                            $"the session did not return to the main menu within {TransitionWaitSeconds} s");
                    await Task.Delay(PollInterval).ConfigureAwait(false);
                    continue;
                }
                if (snapshot.Phase == GamePhase.MainMenu)
                    return HttpResult.Ok(new ReturnReply { Ok = true, Phase = "mainMenu" });
                if (Environment.TickCount64 >= deadline)
                    return HttpResult.Unavailable(
                        $"the session did not return to the main menu within {TransitionWaitSeconds} s");
                await Task.Delay(PollInterval).ConfigureAwait(false);
            }
        }
    }
}
