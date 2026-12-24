using System;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/launch: presses Play in the in-process launcher on the game thread.</summary>
    internal static class GameLaunchEndpoint
    {
        private sealed class GameLaunchReply
        {
            public bool Ok { get; set; }

            public string Phase { get; set; } = "launcher";

            public string Launch { get; set; } = "started";
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            LauncherPlayResult result = await request
                .OnGameThread(() => Ck2NetRuntime.LaunchGame())
                .ConfigureAwait(false);
            switch (result.Status)
            {
                case LauncherPlayStatus.Accepted:
                    return HttpResult.Ok(new GameLaunchReply
                    {
                        Ok = true,
                        Phase = "launcher",
                        Launch = "started",
                    });
                case LauncherPlayStatus.PastLauncher:
                    return HttpResult.Conflict("the game is already past the launcher");
                case LauncherPlayStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        "the game is not in a launchable phase (phase: unknown)");
                case LauncherPlayStatus.AlreadyLeaving:
                    return HttpResult.Conflict("the launcher is already launching or exiting");
                case LauncherPlayStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the launcher Play path is unavailable: the launcher UI object was not seen, the Play handler did not resolve, or the callback faulted");
                default:
                    return HttpResult.Error("game launch returned an unknown status");
            }
        }
    }
}
