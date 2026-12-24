using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/character/{id} with optional ?fields=, GET /game/character/{id}/opinion/{otherId}.</summary>
    internal static class GameCharacterEndpoint
    {
        private const int HeaderBytes = 160;
        private const int OpinionHeaderBytes = 32;
        private const int OpinionRecordBytes = 12;
        private const int InitialBuffer = 64 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;
        private const int MaxTraits = 2048;
        private const int MaxModifiers = 4096;
        private const int MaxFlags = 4096;
        private const int MaxOpinionModifiers = 1024;

        private enum CharacterStatus : byte
        {
            Ok = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            BufferTooSmall = 4,
            Unavailable = 5,
            NotFound = 6,
        }

        private enum CharacterOpinionStatus : byte
        {
            Ok = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            BufferTooSmall = 4,
            Unavailable = 5,
            NotFound = 6,
            OtherNotFound = 7,
        }

        private enum CharacterPlayStatus : byte
        {
            Switched = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            NotFound = 4,
            Unavailable = 5,
            Invalid = 6,
        }

        private sealed class CharacterPlayPlayerReply
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;
        }

        private sealed class CharacterPlayReply
        {
            public bool Ok { get; set; } = true;

            public CharacterPlayPlayerReply Player { get; set; } = new();
        }

        private sealed class CharacterPlayResult
        {
            public CharacterPlayStatus Status { get; init; }

            public int PlayerId { get; init; }

            public string PlayerName { get; init; } = string.Empty;
        }

        private static readonly string[] CanonicalFields =
        {
            "id", "name", "age", "birthday", "isFemale", "isAlive", "isLanded", "inCommand", "tier",
            "culture", "religion", "primaryTitle", "liege", "capitalHolding", "traits", "modifiers",
            "flags", "gold", "prestige", "piety", "score", "diplomacy", "martial", "stewardship",
            "intrigue", "learning",
        };

        private static readonly Dictionary<string, string> FieldNames = BuildFieldNames();

        private static Dictionary<string, string> BuildFieldNames()
        {
            var map = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (string field in CanonicalFields)
                map[NormalizeField(field)] = field;
            return map;
        }

        private sealed class CharacterTitleRef
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;

            public int Tier { get; set; }
        }

        private sealed class CharacterPersonRef
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;
        }

        private sealed class CharacterSnapshot
        {
            public int Id { get; init; }

            public string Name { get; init; } = string.Empty;

            public int Age { get; init; }

            public int Birthday { get; init; }

            public bool IsFemale { get; init; }

            public bool IsAlive { get; init; }

            public bool IsLanded { get; init; }

            public bool InCommand { get; init; }

            public int Tier { get; init; }

            public string Culture { get; init; } = string.Empty;

            public string Religion { get; init; } = string.Empty;

            public CharacterTitleRef? PrimaryTitle { get; init; }

            public CharacterPersonRef? Liege { get; init; }

            public CharacterTitleRef? CapitalHolding { get; init; }

            public List<string> Traits { get; init; } = new();

            public List<string> Modifiers { get; init; } = new();

            public List<string> Flags { get; init; } = new();

            public long WealthQ15 { get; init; }

            public int PrestigeMilli { get; init; }

            public int PietyMilli { get; init; }

            public int ScoreMilli { get; init; }

            public int Diplomacy { get; init; }

            public int Martial { get; init; }

            public int Stewardship { get; init; }

            public int Intrigue { get; init; }

            public int Learning { get; init; }
        }

        private sealed class CharacterReadResult
        {
            public CharacterStatus Status { get; init; }

            public CharacterSnapshot? Snapshot { get; init; }
        }

        private sealed class CharacterOpinionModifierSnapshot
        {
            public string Name { get; init; } = string.Empty;

            public int Value { get; init; }

            public int Count { get; init; }
        }

        private sealed class CharacterOpinionSnapshot
        {
            public int Id { get; init; }

            public int Other { get; init; }

            public int Opinion { get; init; }

            public List<CharacterOpinionModifierSnapshot> Modifiers { get; init; } = new();
        }

        private sealed class CharacterOpinionReadResult
        {
            public CharacterOpinionStatus Status { get; init; }

            public CharacterOpinionSnapshot? Snapshot { get; init; }
        }

        private sealed class CharacterOpinionModifierReply
        {
            public string Name { get; set; } = string.Empty;

            public int Value { get; set; }

            public int Count { get; set; }
        }

        private sealed class CharacterOpinionReply
        {
            public bool Ok { get; set; } = true;

            public int Id { get; set; }

            public int Other { get; set; }

            public int Opinion { get; set; }

            public List<CharacterOpinionModifierReply> Modifiers { get; set; } = new();
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            string idText = request.RouteValue("id") ?? string.Empty;
            if (!TryPositiveInt(idText, out int characterId))
                return HttpResult.BadRequest("character id must be a positive integer id");

            if (!TryParseFields(request.QueryValue("fields"), out List<string> fields,
                    out string? fieldError))
                return HttpResult.BadRequest(fieldError ?? "fields is invalid");

            CharacterReadResult read = await request
                .OnGameThread(() => ReadCharacter(characterId))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case CharacterStatus.Ok:
                    break;
                case CharacterStatus.Launcher:
                case CharacterStatus.MainMenu:
                case CharacterStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(read.Status)})");
                case CharacterStatus.NotFound:
                    return HttpResult.NotFound($"no live character with id {characterId}");
                case CharacterStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the character summary is too large to read");
                case CharacterStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the character could not be read: the engine is unavailable");
                default:
                    return HttpResult.Error("character read returned an unknown status");
            }

            CharacterSnapshot snapshot = read.Snapshot!;
            var selected = new HashSet<string>(fields, StringComparer.Ordinal);
            return HttpResult.Ok(BuildReply(snapshot, selected));
        }

        internal static async Task<HttpResult> HandleOpinionAsync(HttpRequest request)
        {
            string idText = request.RouteValue("id") ?? string.Empty;
            if (!TryPositiveInt(idText, out int characterId))
                return HttpResult.BadRequest("character id must be a positive integer id");
            string otherText = request.RouteValue("otherId") ?? string.Empty;
            if (!TryPositiveInt(otherText, out int otherId))
                return HttpResult.BadRequest("other character id must be a positive integer id");

            CharacterOpinionReadResult read = await request
                .OnGameThread(() => ReadCharacterOpinion(characterId, otherId))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case CharacterOpinionStatus.Ok:
                    break;
                case CharacterOpinionStatus.Launcher:
                case CharacterOpinionStatus.MainMenu:
                case CharacterOpinionStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {OpinionPhaseName(read.Status)})");
                case CharacterOpinionStatus.NotFound:
                    return HttpResult.NotFound($"no live character with id {characterId}");
                case CharacterOpinionStatus.OtherNotFound:
                    return HttpResult.NotFound($"no live character with id {otherId}");
                case CharacterOpinionStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the character opinion is too large to read");
                case CharacterOpinionStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the character opinion could not be read: the engine is unavailable");
                default:
                    return HttpResult.Error("character opinion read returned an unknown status");
            }

            CharacterOpinionSnapshot snapshot = read.Snapshot!;
            var reply = new CharacterOpinionReply
            {
                Id = snapshot.Id,
                Other = snapshot.Other,
                Opinion = snapshot.Opinion,
            };
            foreach (CharacterOpinionModifierSnapshot modifier in snapshot.Modifiers)
            {
                reply.Modifiers.Add(new CharacterOpinionModifierReply
                {
                    Name = modifier.Name,
                    Value = modifier.Value,
                    Count = modifier.Count,
                });
            }
            return HttpResult.Ok(reply);
        }

        internal static async Task<HttpResult> HandlePlayAsync(HttpRequest request)
        {
            string idText = request.RouteValue("id") ?? string.Empty;
            if (!TryPositiveInt(idText, out int characterId))
                return HttpResult.BadRequest("character id must be a positive integer id");

            CharacterPlayResult play = await request
                .OnGameThread(() => PlayCharacter(characterId))
                .ConfigureAwait(false);
            switch (play.Status)
            {
                case CharacterPlayStatus.Switched:
                    break;
                case CharacterPlayStatus.Launcher:
                case CharacterPlayStatus.MainMenu:
                case CharacterPlayStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PlayPhaseName(play.Status)})");
                case CharacterPlayStatus.NotFound:
                    return HttpResult.NotFound($"no live character with id {characterId}");
                case CharacterPlayStatus.Invalid:
                    return HttpResult.BadRequest("the play request is invalid");
                case CharacterPlayStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the active player could not be switched: the engine is unavailable, the console play handler did not resolve, or the switch was refused");
                default:
                    return HttpResult.Error("character play returned an unknown status");
            }
            return HttpResult.Ok(new CharacterPlayReply
            {
                Player = new CharacterPlayPlayerReply
                {
                    Id = play.PlayerId,
                    Name = play.PlayerName,
                },
            });
        }

        private static Dictionary<string, object?> BuildReply(CharacterSnapshot snapshot,
            HashSet<string> selected)
        {
            var reply = new Dictionary<string, object?> { ["ok"] = true };
            foreach (string field in CanonicalFields)
            {
                if (!selected.Contains(field)) continue;
                reply[field] = field switch
                {
                    "id" => snapshot.Id,
                    "name" => snapshot.Name,
                    "age" => snapshot.Age,
                    "birthday" => snapshot.Birthday > 0
                        ? snapshot.Birthday.ToString("D8", CultureInfo.InvariantCulture)
                        : null,
                    "isFemale" => snapshot.IsFemale,
                    "isAlive" => snapshot.IsAlive,
                    "isLanded" => snapshot.IsLanded,
                    "inCommand" => snapshot.InCommand,
                    "tier" => snapshot.Tier,
                    "culture" => snapshot.Culture,
                    "religion" => snapshot.Religion,
                    "primaryTitle" => snapshot.PrimaryTitle,
                    "liege" => snapshot.Liege,
                    "capitalHolding" => snapshot.CapitalHolding,
                    "traits" => snapshot.Traits,
                    "modifiers" => snapshot.Modifiers,
                    "flags" => snapshot.Flags,
                    "gold" => snapshot.WealthQ15 / 32768.0,
                    "prestige" => snapshot.PrestigeMilli / 1000.0,
                    "piety" => snapshot.PietyMilli / 1000.0,
                    "score" => snapshot.ScoreMilli / 1000.0,
                    "diplomacy" => snapshot.Diplomacy,
                    "martial" => snapshot.Martial,
                    "stewardship" => snapshot.Stewardship,
                    "intrigue" => snapshot.Intrigue,
                    "learning" => snapshot.Learning,
                    _ => null,
                };
            }
            return reply;
        }

        private static string NormalizeField(string name) => name.Replace("_", string.Empty)
            .ToLowerInvariant();

        private static bool TryParseFields(string? text, out List<string> fields,
            out string? error)
        {
            fields = new List<string>();
            error = null;
            if (text == null)
            {
                fields.AddRange(CanonicalFields);
                return true;
            }
            if (text.Length == 0)
            {
                error = "fields must name at least one field";
                return false;
            }
            var chosen = new HashSet<string>(StringComparer.Ordinal);
            foreach (string raw in text.Split(','))
            {
                string token = raw.Trim();
                if (token.Length == 0)
                {
                    error = "fields contains an empty field name";
                    return false;
                }
                if (!FieldNames.TryGetValue(NormalizeField(token), out string? canonical))
                {
                    error = $"unknown field '{token}'";
                    return false;
                }
                chosen.Add(canonical);
            }
            foreach (string field in CanonicalFields)
            {
                if (chosen.Contains(field)) fields.Add(field);
            }
            return true;
        }

        private static unsafe CharacterReadResult ReadCharacter(int characterId)
        {
            var empty = new CharacterReadResult { Status = CharacterStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ReadCharacter == null) return empty;

            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)CharacterStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    status = table.ReadCharacter(characterId, (nint)pointer, buffer.Length,
                        &written);
                }
                if (status != (byte)CharacterStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)CharacterStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)CharacterStatus.Ok)
            {
                CharacterStatus mapped = status <= (byte)CharacterStatus.NotFound
                    ? (CharacterStatus)status
                    : CharacterStatus.Unavailable;
                return new CharacterReadResult { Status = mapped };
            }
            if (written < HeaderBytes || written > buffer.Length) return empty;

            try
            {
                fixed (byte* pointer = buffer)
                {
                    int version = ReadInt(pointer, 0, written);
                    int headerSize = ReadInt(pointer, 4, written);
                    if (version != 1 || headerSize != HeaderBytes) return empty;

                    string? primaryName = ReadString(pointer, written,
                        ReadInt(pointer, 100, written));
                    int primaryId = ReadInt(pointer, 92, written);
                    CharacterTitleRef? primary = primaryId >= 0 || !string.IsNullOrEmpty(primaryName)
                        ? new CharacterTitleRef
                        {
                            Id = primaryId,
                            Name = primaryName ?? string.Empty,
                            Tier = ReadInt(pointer, 96, written),
                        }
                        : null;

                    int liegeId = ReadInt(pointer, 104, written);
                    string? liegeName = ReadString(pointer, written,
                        ReadInt(pointer, 108, written));
                    CharacterPersonRef? liege = liegeId >= 0
                        ? new CharacterPersonRef
                        {
                            Id = liegeId,
                            Name = liegeName ?? string.Empty,
                        }
                        : null;

                    int capitalId = ReadInt(pointer, 112, written);
                    string? capitalName = ReadString(pointer, written,
                        ReadInt(pointer, 120, written));
                    CharacterTitleRef? capital = capitalId >= 0 || !string.IsNullOrEmpty(capitalName)
                        ? new CharacterTitleRef
                        {
                            Id = capitalId,
                            Name = capitalName ?? string.Empty,
                            Tier = ReadInt(pointer, 116, written),
                        }
                        : null;

                    var snapshot = new CharacterSnapshot
                    {
                        Id = ReadInt(pointer, 16, written),
                        Name = ReadString(pointer, written, ReadInt(pointer, 80, written))
                            ?? string.Empty,
                        Age = ReadInt(pointer, 20, written),
                        Birthday = ReadInt(pointer, 24, written),
                        IsFemale = ReadInt(pointer, 28, written) != 0,
                        IsAlive = ReadInt(pointer, 32, written) != 0,
                        IsLanded = ReadInt(pointer, 36, written) != 0,
                        InCommand = ReadInt(pointer, 40, written) != 0,
                        Tier = ReadInt(pointer, 44, written),
                        PrestigeMilli = ReadInt(pointer, 48, written),
                        PietyMilli = ReadInt(pointer, 52, written),
                        ScoreMilli = ReadInt(pointer, 56, written),
                        Diplomacy = ReadInt(pointer, 60, written),
                        Martial = ReadInt(pointer, 64, written),
                        Stewardship = ReadInt(pointer, 68, written),
                        Intrigue = ReadInt(pointer, 72, written),
                        Learning = ReadInt(pointer, 76, written),
                        Culture = ReadString(pointer, written, ReadInt(pointer, 84, written))
                            ?? string.Empty,
                        Religion = ReadString(pointer, written, ReadInt(pointer, 88, written))
                            ?? string.Empty,
                        PrimaryTitle = primary,
                        Liege = liege,
                        CapitalHolding = capital,
                        Traits = ReadStringList(pointer, written, ReadInt(pointer, 124, written),
                            ReadInt(pointer, 128, written), MaxTraits),
                        Modifiers = ReadStringList(pointer, written, ReadInt(pointer, 132, written),
                            ReadInt(pointer, 136, written), MaxModifiers),
                        Flags = ReadStringList(pointer, written, ReadInt(pointer, 140, written),
                            ReadInt(pointer, 144, written), MaxFlags),
                        WealthQ15 = ReadLong(pointer, 8, written),
                    };
                    return new CharacterReadResult
                    {
                        Status = CharacterStatus.Ok,
                        Snapshot = snapshot,
                    };
                }
            }
            catch (AccessViolationException)
            {
                return empty;
            }
        }

        private static unsafe CharacterOpinionReadResult ReadCharacterOpinion(int characterId,
            int otherId)
        {
            var empty = new CharacterOpinionReadResult { Status = CharacterOpinionStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ReadCharacterOpinion == null) return empty;

            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)CharacterOpinionStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    status = table.ReadCharacterOpinion(characterId, otherId, (nint)pointer,
                        buffer.Length, &written);
                }
                if (status != (byte)CharacterOpinionStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)CharacterOpinionStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)CharacterOpinionStatus.Ok)
            {
                CharacterOpinionStatus mapped = status <= (byte)CharacterOpinionStatus.OtherNotFound
                    ? (CharacterOpinionStatus)status
                    : CharacterOpinionStatus.Unavailable;
                return new CharacterOpinionReadResult { Status = mapped };
            }
            if (written < OpinionHeaderBytes || written > buffer.Length) return empty;

            try
            {
                fixed (byte* pointer = buffer)
                {
                    int version = ReadInt(pointer, 0, written);
                    int headerSize = ReadInt(pointer, 4, written);
                    if (version != 1 || headerSize != OpinionHeaderBytes) return empty;
                    int count = ReadInt(pointer, 20, written);
                    int recordsOffset = ReadInt(pointer, 24, written);
                    var snapshot = new CharacterOpinionSnapshot
                    {
                        Id = ReadInt(pointer, 8, written),
                        Other = ReadInt(pointer, 12, written),
                        Opinion = ReadInt(pointer, 16, written),
                    };
                    if (count > 0)
                    {
                        if (count > MaxOpinionModifiers || recordsOffset < OpinionHeaderBytes ||
                            recordsOffset > written ||
                            count > (written - recordsOffset) / OpinionRecordBytes)
                            return empty;
                        for (int index = 0; index < count; ++index)
                        {
                            int at = recordsOffset + index * OpinionRecordBytes;
                            int nameOffset = ReadInt(pointer, at, written);
                            string? name = ReadString(pointer, written, nameOffset);
                            if (name == null) continue;
                            snapshot.Modifiers.Add(new CharacterOpinionModifierSnapshot
                            {
                                Name = name,
                                Value = ReadInt(pointer, at + 4, written),
                                Count = ReadInt(pointer, at + 8, written),
                            });
                        }
                    }
                    return new CharacterOpinionReadResult
                    {
                        Status = CharacterOpinionStatus.Ok,
                        Snapshot = snapshot,
                    };
                }
            }
            catch (AccessViolationException)
            {
                return empty;
            }
        }

        private static string PhaseName(CharacterStatus status) => status switch
        {
            CharacterStatus.Launcher => "launcher",
            CharacterStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };

        private static string OpinionPhaseName(CharacterOpinionStatus status) => status switch
        {
            CharacterOpinionStatus.Launcher => "launcher",
            CharacterOpinionStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };

        private static string PlayPhaseName(CharacterPlayStatus status) => status switch
        {
            CharacterPlayStatus.Launcher => "launcher",
            CharacterPlayStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };

        private static unsafe CharacterPlayResult PlayCharacter(int characterId)
        {
            var empty = new CharacterPlayResult { Status = CharacterPlayStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.PlayCharacter == null) return empty;

            int outCharacterId = 0;
            byte status = table.PlayCharacter(characterId, &outCharacterId);
            if (status != (byte)CharacterPlayStatus.Switched)
            {
                CharacterPlayStatus mapped = status <= (byte)CharacterPlayStatus.Invalid
                    ? (CharacterPlayStatus)status
                    : CharacterPlayStatus.Unavailable;
                return new CharacterPlayResult { Status = mapped };
            }

            // The reply reports the active-player pair /game/status reads after the switch; the
            // same read publishes the status snapshot so a stalled status request right after
            // this route answers 200 still reports the new player.
            GameStatusSnapshot snapshot = GameStatusEndpoint.ReadAndPublishOnGameThread();
            return new CharacterPlayResult
            {
                Status = CharacterPlayStatus.Switched,
                PlayerId = snapshot.PlayerId ?? outCharacterId,
                PlayerName = snapshot.PlayerName ?? string.Empty,
            };
        }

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

        private static unsafe long ReadLong(byte* pointer, int offset, int length)
        {
            if (offset < 0 || offset + 8 > length) return 0;
            return *(long*)(pointer + offset);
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

        private static unsafe List<string> ReadStringList(byte* pointer, int length, int count,
            int arrayOffset, int maxCount)
        {
            var list = new List<string>();
            if (count <= 0 || count > maxCount) return list;
            if (arrayOffset < 0 || arrayOffset > length ||
                count > (length - arrayOffset) / sizeof(int))
                return list;
            for (int index = 0; index < count; ++index)
            {
                string? text = ReadString(pointer, length,
                    ReadInt(pointer, arrayOffset + index * sizeof(int), length));
                if (text != null) list.Add(text);
            }
            return list;
        }
    }
}
