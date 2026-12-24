using System.Globalization;
using System.Runtime.InteropServices;

namespace Ck2Net.Api
{
    internal enum GamePhase
    {
        Unknown = 0,
        Launcher = 1,
        MainMenu = 2,
        InGame = 3,
    }

    /// <summary>One copied game-status read: plain C# values only, never an engine handle.</summary>
    internal sealed class GameStatusSnapshot
    {
        internal static readonly GameStatusSnapshot Unknown = new() { Phase = GamePhase.Unknown };

        internal GamePhase Phase { get; init; }

        internal bool? Paused { get; init; }

        internal bool? PausedByEvent { get; init; }

        internal int? Speed { get; init; }

        internal string? Date { get; init; }

        internal int? PlayerId { get; init; }

        internal string? PlayerName { get; init; }
    }

    internal static unsafe partial class Ck2NetRuntime
    {
        internal const int GameStatusSlots = 10;
        internal const int GameStatusNameCapacity = 256;

        /// <summary>Calls ABI word ReadGameStatus (161). Run it on the game thread; the result is copied plain values.</summary>
        internal static GameStatusSnapshot ReadGameStatus()
        {
            if (!_bound)
                return GameStatusSnapshot.Unknown;

            int* values = stackalloc int[GameStatusSlots];
            for (int slot = 0; slot < GameStatusSlots; ++slot)
                values[slot] = 0;
            byte* name = stackalloc byte[GameStatusNameCapacity];
            name[0] = 0;
            name[GameStatusNameCapacity - 1] = 0;

            byte written = Host.ReadGameStatus(values, name, GameStatusNameCapacity);
            if (written == 0)
                return GameStatusSnapshot.Unknown;

            GamePhase phase = values[0] switch
            {
                1 => GamePhase.Launcher,
                2 => GamePhase.MainMenu,
                3 => GamePhase.InGame,
                _ => GamePhase.Unknown,
            };
            if (phase != GamePhase.InGame)
                return new GameStatusSnapshot { Phase = phase };

            bool? paused = values[1] != 0 ? values[2] != 0 : null;
            // Slot 2 is the effective paused state (manual pause byte or the engine event-wait
            // stop); slot 9 is pausedByEvent: -1 unknown/omit, 0 false, 1 true.
            bool? pausedByEvent = null;
            if (paused.HasValue)
            {
                if (values[9] == 0)
                    pausedByEvent = false;
                else if (values[9] == 1)
                    pausedByEvent = true;
            }
            int? speed = values[3] != 0 && values[4] >= 1 && values[4] <= 5 ? values[4] : null;
            string? date = values[5] != 0
                ? values[6].ToString("D8", CultureInfo.InvariantCulture)
                : null;
            int? playerId = null;
            string? playerName = null;
            if (values[7] != 0)
            {
                playerId = values[8];
                playerName = Marshal.PtrToStringUTF8((nint)name) ?? string.Empty;
            }

            return new GameStatusSnapshot
            {
                Phase = phase,
                Paused = paused,
                PausedByEvent = pausedByEvent,
                Speed = speed,
                Date = date,
                PlayerId = playerId,
                PlayerName = playerName,
            };
        }
    }
}
