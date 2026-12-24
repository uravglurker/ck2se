namespace Ck2Net.Api
{
    /// <summary>The native /game/time write's status byte (ck2net/gen/abi.csv word 163).</summary>
    internal enum GameTimeStatus : byte
    {
        Applied = 0,
        Launcher = 1,
        MainMenu = 2,
        PhaseUnknown = 3,
        Refused = 4,
        Unavailable = 5,
    }

    /// <summary>One copied game-time write: the effective state, plain values only.</summary>
    internal readonly struct GameTimeResult
    {
        internal GameTimeResult(GameTimeStatus status, bool paused, int speed, int? pauseOn)
        {
            Status = status;
            Paused = paused;
            Speed = speed;
            PauseOn = pauseOn;
        }

        internal GameTimeStatus Status { get; }

        internal bool Paused { get; }

        internal int Speed { get; }

        /// <summary>The armed pauseOn date as YYYYMMDD, or null when none is armed.</summary>
        internal int? PauseOn { get; }
    }

    internal static unsafe partial class Ck2NetRuntime
    {
        private const int GameTimeFlagPause = 1;
        private const int GameTimeFlagSpeed = 2;
        private const int GameTimeFlagPauseOn = 4;

        /// <summary>Calls ABI word GameTimeWrite (163). Run it on the game thread; only supplied fields are written (pauseOn 0 clears).</summary>
        internal static GameTimeResult WriteGameTime(bool? pause, int? speed, int? pauseOn)
        {
            if (!_bound)
                return new GameTimeResult(GameTimeStatus.Unavailable, false, 0, null);

            int* request = stackalloc int[4];
            int* reply = stackalloc int[3];
            int flags = 0;
            if (pause.HasValue)
            {
                flags |= GameTimeFlagPause;
                request[1] = pause.Value ? 1 : 0;
            }
            if (speed.HasValue)
            {
                flags |= GameTimeFlagSpeed;
                request[2] = speed.Value;
            }
            if (pauseOn.HasValue)
            {
                flags |= GameTimeFlagPauseOn;
                request[3] = pauseOn.Value;
            }
            request[0] = flags;
            reply[0] = 0;
            reply[1] = 0;
            reply[2] = 0;

            byte status = Host.GameTimeWrite(request, reply);
            GameTimeStatus parsed = status <= (byte)GameTimeStatus.Unavailable
                ? (GameTimeStatus)status
                : GameTimeStatus.Unavailable;
            if (parsed != GameTimeStatus.Applied)
                return new GameTimeResult(parsed, false, 0, null);
            return new GameTimeResult(parsed, reply[0] != 0, reply[1],
                reply[2] > 0 ? reply[2] : null);
        }
    }
}
