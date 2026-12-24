using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/minor-titles, GET /game/character/{id}/minor-titles and POST /game/character/{id}/minor-title: list minor titles and grant/revoke one.</summary>
    internal static class GameMinorTitlesEndpoint
    {
        private const int OperationListAll = 0;
        private const int OperationListHeld = 1;
        private const int OperationSet = 2;
        private const int HeaderBytes = 24;
        private const int RecordBytes = 16;
        private const int InitialBuffer = 16 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;
        private const int MaxTitles = 4096;
        private const int MaxTitleLength = 256;

        private enum MinorTitleStatus : byte
        {
            Ok = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            BufferTooSmall = 4,
            Unavailable = 5,
            CharacterNotFound = 6,
            TitleNotFound = 7,
            Invalid = 8,
        }

        private sealed class MinorTitleReply
        {
            public string Name { get; set; } = string.Empty;

            public int Ordinal { get; set; }

            public bool AllowedToHold { get; set; }

            public bool AllowedToGrant { get; set; }
        }

        private sealed class MinorTitlesReply
        {
            public bool Ok { get; set; } = true;

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? Character { get; set; }

            public int Count { get; set; }

            public List<MinorTitleReply> Titles { get; set; } = new();
        }

        private sealed class MinorTitleWriteRequest
        {
            public JsonElement Title { get; set; }

            public JsonElement Grant { get; set; }
        }

        private sealed class MinorTitleWriteReply
        {
            public bool Ok { get; set; } = true;

            public int Character { get; set; }

            public string Title { get; set; } = string.Empty;

            public int Ordinal { get; set; }

            public bool Held { get; set; }
        }

        private sealed class MinorTitleSnapshot
        {
            public string Name { get; init; } = string.Empty;

            public int Ordinal { get; init; }

            public bool AllowedToHold { get; init; }

            public bool AllowedToGrant { get; init; }
        }

        private sealed class MinorTitlesReadResult
        {
            public MinorTitleStatus Status { get; init; }

            public List<MinorTitleSnapshot> Titles { get; init; } = new();
        }

        private sealed class MinorTitleWriteResult
        {
            public MinorTitleStatus Status { get; init; }

            public int Ordinal { get; init; }

            public bool Held { get; init; }
        }

        internal static async Task<HttpResult> HandleListAsync(HttpRequest request)
        {
            MinorTitlesReadResult read = await request
                .OnGameThread(() => ReadTitles(OperationListAll, 0))
                .ConfigureAwait(false);
            return BuildListResult(read, null);
        }

        internal static async Task<HttpResult> HandleCharacterAsync(HttpRequest request)
        {
            string idText = request.RouteValue("id") ?? string.Empty;
            if (!TryPositiveInt(idText, out int characterId))
                return HttpResult.BadRequest("character id must be a positive integer id");

            MinorTitlesReadResult read = await request
                .OnGameThread(() => ReadTitles(OperationListHeld, characterId))
                .ConfigureAwait(false);
            return BuildListResult(read, characterId);
        }

        internal static async Task<HttpResult> HandleSetAsync(HttpRequest request)
        {
            string idText = request.RouteValue("id") ?? string.Empty;
            if (!TryPositiveInt(idText, out int characterId))
                return HttpResult.BadRequest("character id must be a positive integer id");

            MinorTitleWriteRequest? body = request.Body<MinorTitleWriteRequest>();
            if (body == null)
                return HttpResult.BadRequest("title and grant are required");
            if (body.Title.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("title must be a string name");
            string title = body.Title.GetString()?.Trim() ?? string.Empty;
            if (title.Length == 0)
                return HttpResult.BadRequest("title is required");
            if (!IsValidTitleName(title))
                return HttpResult.BadRequest(
                    $"title must be 1 to {MaxTitleLength} script characters without whitespace");
            if (body.Grant.ValueKind != JsonValueKind.True &&
                body.Grant.ValueKind != JsonValueKind.False)
                return HttpResult.BadRequest("grant must be true or false");
            bool grant = body.Grant.GetBoolean();

            MinorTitleWriteResult result = await request
                .OnGameThread(() => SetMinorTitle(characterId, title, grant))
                .ConfigureAwait(false);
            switch (result.Status)
            {
                case MinorTitleStatus.Ok:
                    return HttpResult.Ok(new MinorTitleWriteReply
                    {
                        Character = characterId,
                        Title = title,
                        Ordinal = result.Ordinal,
                        Held = result.Held,
                    });
                case MinorTitleStatus.Launcher:
                case MinorTitleStatus.MainMenu:
                case MinorTitleStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(result.Status)})");
                case MinorTitleStatus.CharacterNotFound:
                    return HttpResult.NotFound($"no live character with id {characterId}");
                case MinorTitleStatus.TitleNotFound:
                    return HttpResult.NotFound($"no minor title named {title}");
                case MinorTitleStatus.Invalid:
                    return HttpResult.BadRequest("the minor title request is invalid");
                case MinorTitleStatus.Unavailable:
                case MinorTitleStatus.BufferTooSmall:
                    return HttpResult.Unavailable(
                        grant
                            ? $"minor title {title} could not be granted: the engine is unavailable or refused the change"
                            : $"minor title {title} could not be revoked: the engine is unavailable or refused the change");
                default:
                    return HttpResult.Error("minor title write returned an unknown status");
            }
        }

        private static HttpResult BuildListResult(MinorTitlesReadResult read, int? characterId)
        {
            switch (read.Status)
            {
                case MinorTitleStatus.Ok:
                    break;
                case MinorTitleStatus.Launcher:
                case MinorTitleStatus.MainMenu:
                case MinorTitleStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(read.Status)})");
                case MinorTitleStatus.CharacterNotFound:
                    return HttpResult.NotFound(characterId.HasValue
                        ? $"no live character with id {characterId.Value}"
                        : "no live character");
                case MinorTitleStatus.TitleNotFound:
                    return HttpResult.NotFound("no minor title");
                case MinorTitleStatus.Invalid:
                    return HttpResult.BadRequest("the minor title request is invalid");
                case MinorTitleStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the minor title list is too large to read");
                case MinorTitleStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the minor titles could not be read: the engine is unavailable");
                default:
                    return HttpResult.Error("minor title read returned an unknown status");
            }

            var reply = new MinorTitlesReply { Character = characterId, Count = read.Titles.Count };
            foreach (MinorTitleSnapshot snapshot in read.Titles)
            {
                reply.Titles.Add(new MinorTitleReply
                {
                    Name = snapshot.Name,
                    Ordinal = snapshot.Ordinal,
                    AllowedToHold = snapshot.AllowedToHold,
                    AllowedToGrant = snapshot.AllowedToGrant,
                });
            }
            return HttpResult.Ok(reply);
        }

        private static bool IsValidTitleName(string title)
        {
            if (Encoding.UTF8.GetByteCount(title) > MaxTitleLength) return false;
            foreach (char c in title)
            {
                if (c <= 0x20 || c >= 0x7f) return false;
            }
            return true;
        }

        private static string PhaseName(MinorTitleStatus status) => status switch
        {
            MinorTitleStatus.Launcher => "launcher",
            MinorTitleStatus.MainMenu => "mainMenu",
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

        private static unsafe MinorTitlesReadResult ReadTitles(int operation, int characterId)
        {
            var empty = new MinorTitlesReadResult { Status = MinorTitleStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.MinorTitleRoute == null) return empty;

            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)MinorTitleStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    status = table.MinorTitleRoute(operation, characterId, 0, 0, (nint)pointer,
                        buffer.Length, &written, null, null);
                }
                if (status != (byte)MinorTitleStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)MinorTitleStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)MinorTitleStatus.Ok)
            {
                MinorTitleStatus mapped = status <= (byte)MinorTitleStatus.Invalid
                    ? (MinorTitleStatus)status
                    : MinorTitleStatus.Unavailable;
                return new MinorTitlesReadResult { Status = mapped };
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
                    int recordsOffset = ReadInt(pointer, 16, written);
                    if (version != 1 || headerSize != HeaderBytes || recordSize != RecordBytes ||
                        count < 0 || count > MaxTitles || recordsOffset < HeaderBytes ||
                        recordsOffset > written ||
                        (long)recordsOffset + (long)count * RecordBytes > written)
                        return empty;

                    var titles = new List<MinorTitleSnapshot>(count);
                    for (int index = 0; index < count; ++index)
                    {
                        int at = recordsOffset + index * RecordBytes;
                        string name = ReadString(pointer, written, ReadInt(pointer, at + 0, written))
                            ?? string.Empty;
                        titles.Add(new MinorTitleSnapshot
                        {
                            Name = name,
                            Ordinal = ReadInt(pointer, at + 4, written),
                            AllowedToHold = ReadInt(pointer, at + 8, written) != 0,
                            AllowedToGrant = ReadInt(pointer, at + 12, written) != 0,
                        });
                    }
                    return new MinorTitlesReadResult
                    {
                        Status = MinorTitleStatus.Ok,
                        Titles = titles,
                    };
                }
            }
            catch (AccessViolationException)
            {
                return empty;
            }
        }

        private static unsafe MinorTitleWriteResult SetMinorTitle(int characterId, string title,
            bool grant)
        {
            var failed = new MinorTitleWriteResult { Status = MinorTitleStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return failed;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.MinorTitleRoute == null) return failed;

            byte[] utf8 = Encoding.UTF8.GetBytes(title + "\0");
            byte status;
            int ordinal = 0;
            int held = 0;
            fixed (byte* text = utf8)
            {
                status = table.MinorTitleRoute(OperationSet, characterId, (nint)text,
                    grant ? 1 : 0, 0, 0, null, &ordinal, &held);
            }
            MinorTitleStatus mapped = status <= (byte)MinorTitleStatus.Invalid
                ? (MinorTitleStatus)status
                : MinorTitleStatus.Unavailable;
            return new MinorTitleWriteResult
            {
                Status = mapped,
                Ordinal = ordinal,
                Held = held != 0,
            };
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
