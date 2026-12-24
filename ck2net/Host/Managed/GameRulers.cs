using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/rulers: live landed rulers filtered by government type and independence.</summary>
    internal static class GameRulersEndpoint
    {
        private const int HeaderBytes = 24;
        private const int RecordBytes = 64;
        private const int InitialBuffer = 64 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;
        private const int DefaultLimit = 100;
        private const int MaxLimit = 1000;
        private const int MaxGovernmentLength = 64;

        private enum RulersStatus : byte
        {
            Ok = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            BufferTooSmall = 4,
            Unavailable = 5,
            Invalid = 6,
        }

        private sealed class RulerTitleReply
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;

            public int Tier { get; set; }
        }

        private sealed class RulerPersonReply
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;
        }

        private sealed class RulerReply
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;

            public int Age { get; set; }

            public bool IsFemale { get; set; }

            public int Tier { get; set; }

            public RulerTitleReply? PrimaryTitle { get; set; }

            public RulerPersonReply? Realm { get; set; }

            public bool Independent { get; set; }

            public string Government { get; set; } = string.Empty;

            public string GovernmentGroup { get; set; } = string.Empty;

            public bool IsPatrician { get; set; }
        }

        private sealed class RulersReply
        {
            public bool Ok { get; set; } = true;

            public int Count { get; set; }

            public int Total { get; set; }

            public List<RulerReply> Rulers { get; set; } = new();
        }

        private sealed class RulersReadResult
        {
            public RulersStatus Status { get; init; }

            public int Total { get; init; }

            public int Count { get; init; }

            public List<RulerReply> Rulers { get; init; } = new();
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            string? governmentText = request.QueryValue("government");
            string? government = null;
            if (governmentText != null)
            {
                if (!IsValidGovernment(governmentText))
                    return HttpResult.BadRequest(
                        "government must be a non-empty government name of at most 64 letters, " +
                        "digits or underscores");
                government = governmentText;
            }

            int independent = -1;
            string? independentText = request.QueryValue("independent");
            bool independentGiven = independentText != null;
            if (independentText != null)
            {
                if (IsTrueToken(independentText))
                    independent = 1;
                else if (IsFalseToken(independentText))
                    independent = 0;
                else
                    return HttpResult.BadRequest("independent must be true or false");
            }
            if (government == null && !independentGiven)
                independent = 1;  // bare GET /game/rulers lists independent rulers

            int limit = DefaultLimit;
            string? limitText = request.QueryValue("limit");
            if (limitText != null)
            {
                if (!TryPositiveInt(limitText, out limit) || limit > MaxLimit)
                    return HttpResult.BadRequest(
                        $"limit must be a positive integer from 1 to {MaxLimit}");
            }

            RulersReadResult read = await request
                .OnGameThread(() => ReadRulers(government, independent, limit))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case RulersStatus.Ok:
                    break;
                case RulersStatus.Launcher:
                case RulersStatus.MainMenu:
                case RulersStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(read.Status)})");
                case RulersStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the ruler list is too large to read");
                case RulersStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the rulers could not be read: the engine is unavailable");
                case RulersStatus.Invalid:
                    return HttpResult.BadRequest("the rulers request is invalid");
                default:
                    return HttpResult.Error("ruler read returned an unknown status");
            }
            return HttpResult.Ok(new RulersReply
            {
                Count = read.Count,
                Total = read.Total,
                Rulers = read.Rulers,
            });
        }

        private static bool IsValidGovernment(string text)
        {
            if (text.Length == 0 || text.Length > MaxGovernmentLength) return false;
            foreach (char c in text)
            {
                bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
                bool digit = c >= '0' && c <= '9';
                if (!alpha && !digit && c != '_') return false;
            }
            return true;
        }

        private static bool IsTrueToken(string text) =>
            string.Equals(text, "true", StringComparison.OrdinalIgnoreCase) || text == "1";

        private static bool IsFalseToken(string text) =>
            string.Equals(text, "false", StringComparison.OrdinalIgnoreCase) || text == "0";

        private static unsafe RulersReadResult ReadRulers(string? government, int independent,
            int limit)
        {
            var empty = new RulersReadResult { Status = RulersStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ReadRulers == null) return empty;

            byte[]? governmentBytes = government != null
                ? Encoding.UTF8.GetBytes(government + "\0")
                : null;
            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)RulersStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    if (governmentBytes == null)
                    {
                        status = table.ReadRulers(0, independent, limit, (nint)pointer,
                            buffer.Length, &written);
                    }
                    else
                    {
                        fixed (byte* governmentPointer = governmentBytes)
                        {
                            status = table.ReadRulers((nint)governmentPointer, independent, limit,
                                (nint)pointer, buffer.Length, &written);
                        }
                    }
                }
                if (status != (byte)RulersStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)RulersStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)RulersStatus.Ok)
            {
                RulersStatus mapped = status <= (byte)RulersStatus.Invalid
                    ? (RulersStatus)status
                    : RulersStatus.Unavailable;
                return new RulersReadResult { Status = mapped };
            }
            if (written < HeaderBytes || written > buffer.Length) return empty;

            try
            {
                fixed (byte* pointer = buffer)
                {
                    int version = ReadInt(pointer, 0, written);
                    int headerSize = ReadInt(pointer, 4, written);
                    int recordSize = ReadInt(pointer, 8, written);
                    int count = ReadInt(pointer, 12, written);
                    int total = ReadInt(pointer, 16, written);
                    if (version != 1 || headerSize != HeaderBytes || recordSize != RecordBytes)
                        return empty;
                    if (count < 0 || count > MaxLimit || total < count) return empty;
                    long recordsEnd = headerSize + (long)count * recordSize;
                    if (recordsEnd > written) return empty;

                    var rulers = new List<RulerReply>(count);
                    for (int index = 0; index < count; ++index)
                    {
                        int at = headerSize + index * recordSize;
                        int primaryId = ReadInt(pointer, at + 24, written);
                        int primaryTier = ReadInt(pointer, at + 28, written);
                        string? primaryName = ReadString(pointer, written,
                            ReadInt(pointer, at + 32, written));
                        RulerTitleReply? primary = primaryId >= 0 ||
                            !string.IsNullOrEmpty(primaryName)
                            ? new RulerTitleReply
                            {
                                Id = primaryId,
                                Name = primaryName ?? string.Empty,
                                Tier = primaryTier,
                            }
                            : null;

                        int realmId = ReadInt(pointer, at + 36, written);
                        string? realmName = ReadString(pointer, written,
                            ReadInt(pointer, at + 40, written));
                        RulerPersonReply? realm = realmId >= 0 || !string.IsNullOrEmpty(realmName)
                            ? new RulerPersonReply
                            {
                                Id = realmId,
                                Name = realmName ?? string.Empty,
                            }
                            : null;

                        rulers.Add(new RulerReply
                        {
                            Id = ReadInt(pointer, at, written),
                            Age = ReadInt(pointer, at + 4, written),
                            IsFemale = ReadInt(pointer, at + 8, written) != 0,
                            Tier = ReadInt(pointer, at + 12, written),
                            Independent = ReadInt(pointer, at + 16, written) != 0,
                            IsPatrician = ReadInt(pointer, at + 20, written) != 0,
                            PrimaryTitle = primary,
                            Realm = realm,
                            Name = ReadString(pointer, written,
                                ReadInt(pointer, at + 44, written)) ?? string.Empty,
                            Government = ReadString(pointer, written,
                                ReadInt(pointer, at + 48, written)) ?? string.Empty,
                            GovernmentGroup = ReadString(pointer, written,
                                ReadInt(pointer, at + 52, written)) ?? string.Empty,
                        });
                    }
                    return new RulersReadResult
                    {
                        Status = RulersStatus.Ok,
                        Count = count,
                        Total = total,
                        Rulers = rulers,
                    };
                }
            }
            catch (AccessViolationException)
            {
                return empty;
            }
        }

        private static string PhaseName(RulersStatus status) => status switch
        {
            RulersStatus.Launcher => "launcher",
            RulersStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };

        private static bool TryPositiveInt(string text, out int value)
        {
            value = 0;
            if (text.Length == 0 || text.Length > 10) return false;
            foreach (char c in text)
            {
                if (c < '0' || c > '9') return false;
            }
            if (!int.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out value))
                return false;
            return value > 0;
        }

        private static unsafe int ReadInt(byte* pointer, int offset, int length)
        {
            if (offset < 0 || offset + 4 > length) return 0;
            return *(int*)(pointer + offset);
        }

        private static unsafe string? ReadString(byte* pointer, int length, int offset)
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
