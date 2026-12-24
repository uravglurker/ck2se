using System.Runtime.InteropServices;
using System.Text;

namespace Ck2Net.Api
{
    /// <summary>The native fire's status byte (ck2net/gen/abi.csv word 162).</summary>
    internal enum EventFireStatus : byte
    {
        Fired = 0,
        Launcher = 1,
        MainMenu = 2,
        PhaseUnknown = 3,
        NoSuchEvent = 4,
        PlayerUnavailable = 5,
        EngineUnavailable = 6,
        NotFireable = 7,
        Faulted = 8,
        CharacterNotFound = 9,
        InvalidRequest = 10,
    }

    /// <summary>One copied result of the on-demand fire: plain ids, never a handle.</summary>
    internal readonly struct EventFireResult
    {
        internal EventFireResult(EventFireStatus status, int eventId, int characterId)
        {
            Status = status;
            EventId = eventId;
            CharacterId = characterId;
        }

        internal EventFireStatus Status { get; }

        internal int EventId { get; }

        internal int CharacterId { get; }
    }

    internal static unsafe partial class Ck2NetRuntime
    {
        /// <summary>Calls ABI word FireEventForPlayer (162). Run it on the game thread; the result is copied plain values.</summary>
        internal static EventFireResult FireEventForPlayer(string name)
        {
            if (!_bound)
                return new EventFireResult(EventFireStatus.EngineUnavailable, 0, 0);

            byte[] utf8 = Encoding.UTF8.GetBytes(name + "\0");
            int eventId = 0;
            int characterId = 0;
            byte status;
            fixed (byte* text = utf8)
                status = Host.FireEventForPlayer((nint)text, &eventId, &characterId);
            EventFireStatus parsed = status <= (byte)EventFireStatus.InvalidRequest
                ? (EventFireStatus)status
                : EventFireStatus.Faulted;
            return new EventFireResult(parsed, eventId, characterId);
        }

        /// <summary>Calls ABI word FireEventForCharacter (180): fires name in characterId's scope. Run it on the game thread; the result is copied plain values.</summary>
        internal static EventFireResult FireEventForCharacter(string name, int characterId)
        {
            if (!_bound)
                return new EventFireResult(EventFireStatus.EngineUnavailable, 0, 0);

            byte[] utf8 = Encoding.UTF8.GetBytes(name + "\0");
            int eventId = 0;
            int targetId = 0;
            byte status;
            fixed (byte* text = utf8)
                status = Host.FireEventForCharacter((nint)text, characterId, &eventId, &targetId);
            EventFireStatus parsed = status <= (byte)EventFireStatus.InvalidRequest
                ? (EventFireStatus)status
                : EventFireStatus.Faulted;
            return new EventFireResult(parsed, eventId, targetId);
        }

        /// <summary>Calls ABI word FireEventWithController (192): controller 0 auto, 1 player, 2 ai. Run it on the game thread; the result is copied plain values.</summary>
        internal static EventFireResult FireEventWithController(string name, int characterId,
            int controller)
        {
            if (!_bound)
                return new EventFireResult(EventFireStatus.EngineUnavailable, 0, 0);

            byte[] utf8 = Encoding.UTF8.GetBytes(name + "\0");
            int eventId = 0;
            int targetId = 0;
            byte status;
            fixed (byte* text = utf8)
                status = Host.FireEventWithController((nint)text, characterId, controller,
                    &eventId, &targetId);
            EventFireStatus parsed = status <= (byte)EventFireStatus.InvalidRequest
                ? (EventFireStatus)status
                : EventFireStatus.Faulted;
            return new EventFireResult(parsed, eventId, targetId);
        }
    }
}
