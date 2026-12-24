using System.Text;

namespace Ck2Net.Api
{
    /// <summary>The native save load's status byte (ck2net/gen/abi.csv words 165 and 172).</summary>
    /// <remarks>0 loaded (world holds the save; phase 2 mainMenu), 1 launcher, 2 phase unknown, 3 missing/unreadable or path refused, 4 save engine unavailable, 5 load faulted, 6 saved player character unavailable, 7 refused: a session is in progress (inGame) and the live session is kept.</remarks>
    internal enum GameLoadStatus : byte
    {
        Loaded = 0,
        Launcher = 1,
        PhaseUnknown = 2,
        Missing = 3,
        EngineUnavailable = 4,
        Faulted = 5,
        PlayerUnavailable = 6,
        RefusedInGame = 7,
    }

    /// <summary>One copied result of the game-thread load: the status and the phase it ran in.</summary>
    internal readonly struct GameLoadResult
    {
        internal GameLoadResult(GameLoadStatus status, int phase)
        {
            Status = status;
            Phase = phase;
        }

        internal GameLoadStatus Status { get; }

        /// <summary>The phase on status Loaded (always 2, mainMenu), 0 on every refusal.</summary>
        internal int Phase { get; }
    }

    /// <summary>The native frontend launch arm's status byte (ck2net/gen/abi.csv word 171).</summary>
    /// <remarks>0 armed, 1 already launching or already inGame, 2 not in the main menu, 3 frontend launch not armable, 4 fault.</remarks>
    internal enum ArmFrontendLaunchStatus : byte
    {
        Armed = 0,
        AlreadyLaunching = 1,
        NotMainMenu = 2,
        Unavailable = 3,
        Faulted = 4,
    }

    internal static unsafe partial class Ck2NetRuntime
    {
        /// <summary>Calls ABI word ArmFrontendLaunch (171) on the game thread: writes frontend+0x1425 = 1 so the next frontend tick runs the session launch.</summary>
        internal static ArmFrontendLaunchStatus ArmFrontendLaunch()
        {
            if (!_bound || _table.ArmFrontendLaunch == null)
                return ArmFrontendLaunchStatus.Unavailable;

            byte status = _table.ArmFrontendLaunch();
            return status <= (byte)ArmFrontendLaunchStatus.Faulted
                ? (ArmFrontendLaunchStatus)status
                : ArmFrontendLaunchStatus.Faulted;
        }

        internal const int SaveDirectoryCapacity = 2048;

        /// <summary>Reads the game's live active save folder (&lt;active user dir&gt;\save games, the enabled mods' user_dir included) on the game thread (ABI word ReadActiveSaveDirectory 167); empty when it does not resolve.</summary>
        internal static string ReadActiveSaveDirectory()
        {
            string directory = string.Empty;
            if (_bound && _table.ReadActiveSaveDirectory != null)
            {
                byte* buffer = stackalloc byte[SaveDirectoryCapacity];
                int length = _table.ReadActiveSaveDirectory((nint)buffer, SaveDirectoryCapacity);
                if (length > 0 && length < SaveDirectoryCapacity)
                    directory = Encoding.UTF8.GetString(buffer, length);
            }
            return directory;
        }

        /// <summary>Calls ABI word LoadSave (165). Run it on the game thread with the PHYSFS-relative "save games/..." path; plain values only.</summary>
        internal static GameLoadResult LoadSave(string relativePath)
        {
            if (!_bound || _table.LoadSave == null)
                return new GameLoadResult(GameLoadStatus.EngineUnavailable, 0);

            byte[] utf8 = Encoding.UTF8.GetBytes(relativePath + "\0");
            int phase = 0;
            byte status;
            fixed (byte* text = utf8)
                status = _table.LoadSave((nint)text, &phase);
            GameLoadStatus parsed = status <= (byte)GameLoadStatus.RefusedInGame
                ? (GameLoadStatus)status
                : GameLoadStatus.Faulted;
            return new GameLoadResult(parsed, phase);
        }

        /// <summary>Calls ABI word LoadSaveWithPlayer (172): the engine load plus the saved player restore on the game thread; plain values only.</summary>
        internal static GameLoadResult LoadSaveWithPlayer(string relativePath, int playerType, int playerId)
        {
            if (!_bound || _table.LoadSaveWithPlayer == null)
                return new GameLoadResult(GameLoadStatus.EngineUnavailable, 0);

            byte[] utf8 = Encoding.UTF8.GetBytes(relativePath + "\0");
            int phase = 0;
            byte status;
            fixed (byte* text = utf8)
                status = _table.LoadSaveWithPlayer((nint)text, playerType, playerId, &phase);
            GameLoadStatus parsed = status <= (byte)GameLoadStatus.RefusedInGame
                ? (GameLoadStatus)status
                : GameLoadStatus.Faulted;
            return new GameLoadResult(parsed, phase);
        }
    }
}
