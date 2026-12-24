using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

namespace Ck2Net.Api
{
    /// <summary>The flat active-event buffer status byte (ck2net/gen/abi.csv word 169).</summary>
    internal enum ActiveEventsStatus : byte
    {
        Ok = 0,
        Launcher = 1,
        MainMenu = 2,
        PhaseUnknown = 3,
        BufferTooSmall = 4,
        Unavailable = 5,
    }

    /// <summary>The POST /game/events/choice status byte (ck2net/gen/abi.csv word 170).</summary>
    internal enum ActiveEventChoiceStatus : byte
    {
        Selected = 0,
        Launcher = 1,
        MainMenu = 2,
        PhaseUnknown = 3,
        Stale = 4,
        OutOfRange = 5,
        Engine = 6,
    }

    internal sealed class ActiveEventOptionSnapshot
    {
        internal int Index { get; init; }

        internal int RawIndex { get; init; }

        internal string Text { get; init; } = string.Empty;

        /// <summary>Rendered option tooltip text; null when omitted (not requested, a default
        /// acknowledgement option or an unresolved builder), "" when there is no tooltip line.</summary>
        internal string? Tooltip { get; init; }
    }

    internal sealed class ActiveEventCharacterSnapshot
    {
        internal int Id { get; init; }

        internal string Name { get; init; } = string.Empty;
    }

    internal sealed class ActiveEventSnapshot
    {
        internal string Id { get; init; } = string.Empty;

        internal string? Event { get; init; }

        internal int? EventId { get; init; }

        internal int? Kind { get; init; }

        internal int? WindowVariant { get; init; }

        internal string Title { get; init; } = string.Empty;

        internal string Description { get; init; } = string.Empty;

        internal ActiveEventCharacterSnapshot? Character { get; init; }

        internal int? Province { get; init; }

        internal List<ActiveEventOptionSnapshot> Options { get; init; } = new();
    }

    internal sealed class ActiveEventsReadResult
    {
        internal ActiveEventsReadResult(ActiveEventsStatus status, List<ActiveEventSnapshot> events)
        {
            Status = status;
            Events = events;
        }

        internal ActiveEventsStatus Status { get; }

        internal List<ActiveEventSnapshot> Events { get; }
    }

    internal static unsafe partial class Ck2NetRuntime
    {
        private const int ActiveEventsHeaderBytes = 16;
        private const int ActiveEventRecordBytes = 112;
        private const int ActiveEventOptionBytes = 16;
        private const int ActiveEventMaxOptions = 4;
        private const int ActiveEventsInitialBuffer = 64 * 1024;
        private const int ActiveEventsMaxBuffer = 4 * 1024 * 1024;
        private const int ActiveEventsTooltipsBufferVersion = 2;

        /// <summary>Calls ABI word ReadActiveEvents (169). Run it on the game thread; only plain copied values return.</summary>
        internal static ActiveEventsReadResult ReadActiveEvents() => ReadActiveEvents(false);

        /// <summary>Calls ABI word ReadActiveEventsWithTooltips (186) when includeTooltips is set, otherwise word 169; run it on the game thread.</summary>
        internal static ActiveEventsReadResult ReadActiveEvents(bool includeTooltips)
        {
            var empty = new List<ActiveEventSnapshot>();
            if (!_bound)
                return new ActiveEventsReadResult(ActiveEventsStatus.Unavailable, empty);
            if (includeTooltips ? _table.ReadActiveEventsWithTooltips == null
                : _table.ReadActiveEvents == null)
                return new ActiveEventsReadResult(ActiveEventsStatus.Unavailable, empty);

            byte[] buffer = new byte[ActiveEventsInitialBuffer];
            byte status = (byte)ActiveEventsStatus.Unavailable;
            int written = 0;
            int eventCount = 0;
            while (true)
            {
                written = 0;
                eventCount = 0;
                fixed (byte* pointer = buffer)
                {
                    status = includeTooltips
                        ? _table.ReadActiveEventsWithTooltips((nint)pointer, buffer.Length,
                            &written, &eventCount)
                        : _table.ReadActiveEvents((nint)pointer, buffer.Length, &written,
                            &eventCount);
                }
                if (status != (byte)ActiveEventsStatus.BufferTooSmall)
                    break;
                // Rendered option tooltip text can re-roll longer between reads, so retry with
                // headroom over the reported size until the read fits or it passes the cap.
                if (written <= buffer.Length || written > ActiveEventsMaxBuffer)
                {
                    status = (byte)ActiveEventsStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > ActiveEventsMaxBuffer) grown = ActiveEventsMaxBuffer;
                buffer = new byte[(int)grown];
            }

            if (status != (byte)ActiveEventsStatus.Ok)
            {
                ActiveEventsStatus mapped = status <= (byte)ActiveEventsStatus.Unavailable
                    ? (ActiveEventsStatus)status
                    : ActiveEventsStatus.Unavailable;
                return new ActiveEventsReadResult(mapped, empty);
            }
            if (written < ActiveEventsHeaderBytes || written > buffer.Length)
                return new ActiveEventsReadResult(ActiveEventsStatus.Unavailable, empty);

            var events = new List<ActiveEventSnapshot>();
            try
            {
                fixed (byte* pointer = buffer)
                {
                    int version = ReadInt(pointer, 0, written);
                    int recordSize = ReadInt(pointer, 4, written);
                    int headerCount = ReadInt(pointer, 8, written);
                    int expectedVersion = includeTooltips ? ActiveEventsTooltipsBufferVersion : 1;
                    if (version != expectedVersion || recordSize != ActiveEventRecordBytes ||
                        headerCount < 0 ||
                        headerCount > 4096 ||
                        ActiveEventsHeaderBytes + headerCount * ActiveEventRecordBytes > written)
                        return new ActiveEventsReadResult(ActiveEventsStatus.Unavailable, empty);
                    if (eventCount >= 0 && eventCount < headerCount) headerCount = eventCount;

                    for (int index = 0; index < headerCount; ++index)
                    {
                        int baseOffset = ActiveEventsHeaderBytes + index * ActiveEventRecordBytes;
                        string? token = ReadString(pointer, written,
                            ReadInt(pointer, baseOffset + 0, written));
                        if (string.IsNullOrEmpty(token))
                            continue;
                        string? eventName = ReadString(pointer, written,
                            ReadInt(pointer, baseOffset + 4, written));
                        int eventIdRaw = ReadInt(pointer, baseOffset + 8, written);
                        int kindRaw = ReadInt(pointer, baseOffset + 12, written);
                        int variantRaw = ReadInt(pointer, baseOffset + 16, written);
                        int characterIdRaw = ReadInt(pointer, baseOffset + 20, written);
                        string? characterName = ReadString(pointer, written,
                            ReadInt(pointer, baseOffset + 24, written));
                        int provinceRaw = ReadInt(pointer, baseOffset + 28, written);
                        string title = ReadString(pointer, written,
                            ReadInt(pointer, baseOffset + 32, written)) ?? string.Empty;
                        string description = ReadString(pointer, written,
                            ReadInt(pointer, baseOffset + 36, written)) ?? string.Empty;
                        int optionCountRaw = ReadInt(pointer, baseOffset + 40, written);
                        if (optionCountRaw < 0) optionCountRaw = 0;
                        if (optionCountRaw > ActiveEventMaxOptions)
                            optionCountRaw = ActiveEventMaxOptions;

                        var options = new List<ActiveEventOptionSnapshot>(optionCountRaw);
                        for (int optionIndex = 0; optionIndex < optionCountRaw; ++optionIndex)
                        {
                            int optionOffset = baseOffset + 48 + optionIndex * ActiveEventOptionBytes;
                            int displayIndex = ReadInt(pointer, optionOffset + 0, written);
                            int rawIndex = ReadInt(pointer, optionOffset + 4, written);
                            string text = ReadString(pointer, written,
                                ReadInt(pointer, optionOffset + 8, written)) ?? string.Empty;
                            string? tooltip = null;
                            if (includeTooltips)
                            {
                                int tooltipOffset = ReadInt(pointer, optionOffset + 12, written);
                                if (tooltipOffset >= 0)
                                    tooltip = ReadString(pointer, written, tooltipOffset);
                            }
                            options.Add(new ActiveEventOptionSnapshot
                            {
                                Index = displayIndex,
                                RawIndex = rawIndex,
                                Text = text,
                                Tooltip = tooltip,
                            });
                        }

                        ActiveEventCharacterSnapshot? character = null;
                        if (characterIdRaw > 0 && characterName != null)
                            character = new ActiveEventCharacterSnapshot
                            {
                                Id = characterIdRaw,
                                Name = characterName,
                            };

                        events.Add(new ActiveEventSnapshot
                        {
                            Id = token,
                            Event = string.IsNullOrEmpty(eventName) ? null : eventName,
                            EventId = eventIdRaw > 0 ? eventIdRaw : null,
                            Kind = kindRaw >= 0 && kindRaw <= 7 ? kindRaw : null,
                            WindowVariant = variantRaw >= 0 ? variantRaw : null,
                            Title = title,
                            Description = description,
                            Character = character,
                            Province = provinceRaw > 0 ? provinceRaw : null,
                            Options = options,
                        });
                    }
                }
            }
            catch (AccessViolationException)
            {
                return new ActiveEventsReadResult(ActiveEventsStatus.Unavailable, empty);
            }
            return new ActiveEventsReadResult(ActiveEventsStatus.Ok, events);
        }

        /// <summary>Calls ABI word SelectActiveEventOption (170). Run it on the game thread.</summary>
        internal static ActiveEventChoiceStatus SelectActiveEventOption(string tokenId,
            int displayOptionIndex)
        {
            if (!_bound || _table.SelectActiveEventOption == null)
                return ActiveEventChoiceStatus.Engine;
            byte[] utf8 = Encoding.UTF8.GetBytes(tokenId + "\0");
            byte status;
            fixed (byte* text = utf8)
                status = _table.SelectActiveEventOption((nint)text, displayOptionIndex);
            return status <= (byte)ActiveEventChoiceStatus.Engine
                ? (ActiveEventChoiceStatus)status
                : ActiveEventChoiceStatus.Engine;
        }

        private static int ReadInt(byte* pointer, int offset, int length)
        {
            if (offset < 0 || offset + 4 > length) return 0;
            return *(int*)(pointer + offset);
        }

        private static string? ReadString(byte* pointer, int length, int offset)
        {
            if (offset < 0 || offset >= length) return null;
            byte* start = pointer + offset;
            int max = length - offset;
            int span = 0;
            while (span < max && start[span] != 0) ++span;
            if (span == max) return null;
            return Marshal.PtrToStringUTF8((nint)start, span);
        }
    }
}
