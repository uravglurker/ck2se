using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.CompilerServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/decisions and POST /game/decisions/{name}: decision list, evaluation and the engine take path.</summary>
    internal static class GameDecisionsEndpoint
    {
        private const int HeaderBytes = 32;
        private const int RecordBytes = 32;
        private const int RecordBytesV2 = 48;
        private const int MaxDecisions = 2048;
        private const int MaxTargets = 64;
        private static readonly List<int> EmptyTargets = new();
        private const int InitialBuffer = 64 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;

        private enum DecisionsStatus : byte
        {
            Ok = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            BufferTooSmall = 4,
            Unavailable = 5,
            CharacterNotFound = 6,
        }

        private enum DecisionTakeStatus : byte
        {
            Taken = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            NotFound = 4,
            TargetNotFound = 5,
            NotAllowed = 6,
            Engine = 7,
            TargetRequired = 8,
        }

        private sealed class DecisionTooltipsSnapshot
        {
            public string? Description { get; init; }

            public string? Effects { get; init; }

            public string? Conditions { get; init; }

            public string? HighPriority { get; init; }
        }

        private sealed class DecisionSnapshot
        {
            public string Name { get; init; } = string.Empty;

            public string Kind { get; init; } = string.Empty;

            public int Potential { get; init; }

            public int Allow { get; init; }

            public int TargetCount { get; init; } = -1;

            public List<int> Targets { get; init; } = EmptyTargets;

            public DecisionTooltipsSnapshot? Tooltips { get; init; }
        }

        private struct DecisionsWireBuffer
        {
            public byte Status;

            public byte[] Buffer;

            public int Written;
        }

        private sealed class DecisionsReadResult
        {
            public DecisionsStatus Status { get; init; }

            public int CharacterId { get; init; }

            public string CharacterName { get; init; } = string.Empty;

            public List<DecisionSnapshot> Decisions { get; init; } = new();
        }

        private sealed class DecisionCharacterReply
        {
            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;
        }

        private sealed class DecisionTooltipsReply
        {
            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Description { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Effects { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Conditions { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? HighPriority { get; set; }
        }

        private sealed class DecisionReply
        {
            public string Name { get; set; } = string.Empty;

            public string Kind { get; set; } = string.Empty;

            public string Potential { get; set; } = "error";

            public string Allow { get; set; } = "error";

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? TargetCount { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public List<int>? Targets { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public DecisionTooltipsReply? Tooltips { get; set; }
        }

        private sealed class DecisionsReply
        {
            public bool Ok { get; set; }

            public DecisionCharacterReply Character { get; set; } = new();

            public List<DecisionReply> Decisions { get; set; } = new();
        }

        private sealed class TakeDecisionRequest
        {
            public JsonElement Target { get; set; }
        }

        private sealed class TakeDecisionReply
        {
            public bool Ok { get; set; }

            public string Decision { get; set; } = string.Empty;

            public int Character { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? Target { get; set; }
        }

        internal static async Task<HttpResult> HandleListAsync(HttpRequest request)
        {
            int characterId = 0;
            string? characterText = request.QueryValue("character");
            if (characterText != null)
            {
                if (!TryPositiveInt(characterText, out characterId))
                    return HttpResult.BadRequest("character must be a positive integer id");
            }
            bool includeTooltips = false;
            string? tooltipsText = request.QueryValue("tooltips");
            if (tooltipsText != null)
            {
                if (IsTrueToken(tooltipsText))
                    includeTooltips = true;
                else if (IsFalseToken(tooltipsText))
                    includeTooltips = false;
                else
                    return HttpResult.BadRequest("tooltips must be true or false");
            }

            DecisionsReadResult read = await request
                .OnGameThread(() => ReadDecisions(characterId, includeTooltips))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case DecisionsStatus.Ok:
                    break;
                case DecisionsStatus.Launcher:
                case DecisionsStatus.MainMenu:
                case DecisionsStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(read.Status)})");
                case DecisionsStatus.CharacterNotFound:
                    return HttpResult.NotFound($"no live character with id {characterId}");
                case DecisionsStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the decision list is too large to read");
                case DecisionsStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "decisions could not be read: the engine is unavailable or the reply was malformed");
                default:
                    return HttpResult.Error("decisions returned an unknown status");
            }

            var reply = new DecisionsReply
            {
                Ok = true,
                Character = new DecisionCharacterReply
                {
                    Id = read.CharacterId,
                    Name = read.CharacterName,
                },
            };
            foreach (DecisionSnapshot decision in read.Decisions)
            {
                var item = new DecisionReply
                {
                    Name = decision.Name,
                    Kind = decision.Kind,
                    Potential = StateName(decision.Potential),
                    Allow = StateName(decision.Allow),
                };
                if (decision.TargetCount >= 0)
                {
                    item.TargetCount = decision.TargetCount;
                    item.Targets = decision.Targets;
                }
                if (decision.Tooltips != null)
                {
                    item.Tooltips = new DecisionTooltipsReply
                    {
                        Description = decision.Tooltips.Description,
                        Effects = decision.Tooltips.Effects,
                        Conditions = decision.Tooltips.Conditions,
                        HighPriority = decision.Tooltips.HighPriority,
                    };
                }
                reply.Decisions.Add(item);
            }
            return HttpResult.Ok(reply);
        }

        internal static async Task<HttpResult> HandleTakeAsync(HttpRequest request)
        {
            string name = request.RouteValue("decision") ?? string.Empty;
            if (name.Length == 0)
                return HttpResult.BadRequest("the decision name is required");
            if (name.Length > 256)
                return HttpResult.BadRequest("the decision name is too long");

            int target = 0;
            string? queryTarget = request.QueryValue("target");
            if (queryTarget != null)
            {
                if (!TryPositiveInt(queryTarget, out target))
                    return HttpResult.BadRequest("target must be a positive integer id");
            }
            TakeDecisionRequest? body = request.Body<TakeDecisionRequest>();
            if (body?.Target.ValueKind == JsonValueKind.Number)
            {
                if (!TryPositiveInt(body.Target, out int bodyTarget))
                    return HttpResult.BadRequest("target must be a positive integer id");
                target = bodyTarget;
            }
            else if (body != null && body.Target.ValueKind != JsonValueKind.Undefined &&
                     body.Target.ValueKind != JsonValueKind.Null)
            {
                return HttpResult.BadRequest("target must be a positive integer id");
            }

            DecisionTakeResult result = await request
                .OnGameThread(() => TakeDecision(name, target))
                .ConfigureAwait(false);
            switch (result.Status)
            {
                case DecisionTakeStatus.Taken:
                    var reply = new TakeDecisionReply
                    {
                        Ok = true,
                        Decision = name,
                        Character = result.CharacterId,
                    };
                    if (result.TargetId > 0) reply.Target = result.TargetId;
                    return HttpResult.Ok(reply);
                case DecisionTakeStatus.Launcher:
                case DecisionTakeStatus.MainMenu:
                case DecisionTakeStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(result.Status)})");
                case DecisionTakeStatus.NotFound:
                    return HttpResult.NotFound($"no decision named {name}");
                case DecisionTakeStatus.TargetNotFound:
                    return HttpResult.NotFound($"no live character with id {target}");
                case DecisionTakeStatus.NotAllowed:
                    return HttpResult.Conflict(
                        $"decision {name} is not currently allowed for this character{(target > 0 ? " and target" : string.Empty)}");
                case DecisionTakeStatus.TargetRequired:
                    return HttpResult.BadRequest(
                        $"decision {name} is a targeted decision and needs a target character id");
                case DecisionTakeStatus.Engine:
                    return HttpResult.Unavailable(
                        $"decision {name} could not be taken: the engine is unavailable or refused the command");
                default:
                    return HttpResult.Error("decision take returned an unknown status");
            }
        }

        private sealed class DecisionTakeResult
        {
            public DecisionTakeStatus Status { get; init; }

            public int CharacterId { get; init; }

            public int TargetId { get; init; }
        }

        private static DecisionsReadResult ReadDecisions(int characterId, bool includeTooltips)
        {
            DecisionsWireBuffer wire = FetchDecisions(characterId, includeTooltips);
            if (wire.Status != (byte)DecisionsStatus.Ok)
            {
                DecisionsStatus mapped = wire.Status <= (byte)DecisionsStatus.CharacterNotFound
                    ? (DecisionsStatus)wire.Status
                    : DecisionsStatus.Unavailable;
                return new DecisionsReadResult { Status = mapped };
            }
            try
            {
                return DecodeDecisions(wire.Buffer, wire.Written);
            }
            catch (Exception)
            {
                return new DecisionsReadResult { Status = DecisionsStatus.Unavailable };
            }
        }

        [MethodImpl(MethodImplOptions.NoInlining)]
        private static unsafe DecisionsWireBuffer FetchDecisions(int characterId, bool includeTooltips)
        {
            var failed = new DecisionsWireBuffer
            {
                Status = (byte)DecisionsStatus.Unavailable,
                Buffer = Array.Empty<byte>(),
                Written = 0,
            };
            if (!Ck2NetRuntime.IsBound) return failed;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (includeTooltips ? table.ReadDecisionsWithTooltips == null
                    : table.ReadDecisions == null)
                return failed;

            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)DecisionsStatus.Unavailable;
            int written = 0;
            int decisionCount = 0;
            while (true)
            {
                written = 0;
                decisionCount = 0;
                fixed (byte* pointer = buffer)
                {
                    status = includeTooltips
                        ? table.ReadDecisionsWithTooltips((nint)pointer, buffer.Length, &written,
                            &decisionCount, characterId)
                        : table.ReadDecisions((nint)pointer, buffer.Length, &written,
                            &decisionCount, characterId);
                }
                if (status != (byte)DecisionsStatus.BufferTooSmall)
                    break;
                // The native reply reports the exact byte size it needs. Rendered tooltip text
                // can re-roll longer between reads, so retrying at exactly that size can miss by a
                // few bytes; grow with headroom and keep retrying until the read fits or the
                // reported size passes MaxBuffer. written <= buffer.Length means the native call
                // reported no progress, so fail closed.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)DecisionsStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            return new DecisionsWireBuffer
            {
                Status = status,
                Buffer = status == (byte)DecisionsStatus.Ok ? buffer : Array.Empty<byte>(),
                Written = written,
            };
        }

        private static DecisionsReadResult DecodeDecisions(byte[] buffer, int written)
        {
            var malformed = new DecisionsReadResult { Status = DecisionsStatus.Unavailable };
            if (buffer == null || written < HeaderBytes || written > buffer.Length || written > MaxBuffer)
                return malformed;

            int version = ReadInt(buffer, 0, written);
            int recordSize = ReadInt(buffer, 4, written);
            int count = ReadInt(buffer, 8, written);
            int resolvedCharacter = ReadInt(buffer, 12, written);
            int characterNameOffset = ReadInt(buffer, 16, written);
            bool hasTooltipOffsets = version == 2;
            if ((version != 1 && version != 2) ||
                recordSize != (hasTooltipOffsets ? RecordBytesV2 : RecordBytes) ||
                count < 0 || count > MaxDecisions)
                return malformed;
            long recordsEnd = HeaderBytes + (long)count * recordSize;
            if (recordsEnd > written)
                return malformed;
            if (!TryReadString(buffer, written, characterNameOffset, true, out string characterName))
                return malformed;

            var decisions = new List<DecisionSnapshot>(count);
            for (int index = 0; index < count; ++index)
            {
                int baseOffset = HeaderBytes + index * recordSize;
                int nameOffset = ReadInt(buffer, baseOffset, written);
                int kindOffset = ReadInt(buffer, baseOffset + 4, written);
                int potential = ReadInt(buffer, baseOffset + 8, written);
                int allow = ReadInt(buffer, baseOffset + 12, written);
                int targetCount = ReadInt(buffer, baseOffset + 16, written);
                int targetsOffset = ReadInt(buffer, baseOffset + 20, written);
                int targetListCount = ReadInt(buffer, baseOffset + 24, written);
                if (!TryReadString(buffer, written, nameOffset, false, out string name) ||
                    !TryReadString(buffer, written, kindOffset, true, out string kind))
                    return malformed;
                DecisionTooltipsSnapshot? tooltips = null;
                if (hasTooltipOffsets)
                {
                    if (!TryReadOptionalString(buffer, written,
                            ReadInt(buffer, baseOffset + 32, written), out string? description) ||
                        !TryReadOptionalString(buffer, written,
                            ReadInt(buffer, baseOffset + 36, written), out string? effects) ||
                        !TryReadOptionalString(buffer, written,
                            ReadInt(buffer, baseOffset + 40, written), out string? conditions) ||
                        !TryReadOptionalString(buffer, written,
                            ReadInt(buffer, baseOffset + 44, written), out string? highPriority))
                        return malformed;
                    if (description != null || effects != null || conditions != null ||
                        highPriority != null)
                    {
                        tooltips = new DecisionTooltipsSnapshot
                        {
                            Description = description,
                            Effects = effects,
                            Conditions = conditions,
                            HighPriority = highPriority,
                        };
                    }
                }
                if (string.IsNullOrEmpty(name)) continue;
                if (potential < 0 || potential > 2) potential = 2;
                if (allow < 0 || allow > 2) allow = 2;
                if (targetCount < -1) targetCount = -1;
                if (targetListCount < 0) return malformed;
                if (targetsOffset < -1 || targetsOffset > written) return malformed;
                List<int> targets = EmptyTargets;
                if (targetListCount > 0)
                {
                    int capped = targetListCount > MaxTargets ? MaxTargets : targetListCount;
                    long targetsEnd = (long)targetsOffset + (long)capped * 4;
                    if (targetsOffset < 0 || targetsEnd > written) return malformed;
                    targets = new List<int>(capped);
                    for (int targetIndex = 0; targetIndex < capped; ++targetIndex)
                        targets.Add(ReadInt(buffer, targetsOffset + targetIndex * 4, written));
                }
                decisions.Add(new DecisionSnapshot
                {
                    Name = name,
                    Kind = kind,
                    Potential = potential,
                    Allow = allow,
                    TargetCount = targetCount,
                    Targets = targets,
                    Tooltips = tooltips,
                });
            }
            return new DecisionsReadResult
            {
                Status = DecisionsStatus.Ok,
                CharacterId = resolvedCharacter,
                CharacterName = characterName,
                Decisions = decisions,
            };
        }

        private static unsafe DecisionTakeResult TakeDecision(string name, int targetCharacterId)
        {
            var failed = new DecisionTakeResult { Status = DecisionTakeStatus.Engine };
            if (!Ck2NetRuntime.IsBound) return failed;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.TakeDecision == null) return failed;
            byte[] utf8 = Encoding.UTF8.GetBytes(name + "\0");
            byte status;
            int characterId = 0;
            int targetId = 0;
            fixed (byte* text = utf8)
            {
                status = table.TakeDecision((nint)text, targetCharacterId, &characterId, &targetId);
            }
            DecisionTakeStatus mapped = status <= (byte)DecisionTakeStatus.TargetRequired
                ? (DecisionTakeStatus)status
                : DecisionTakeStatus.Engine;
            return new DecisionTakeResult
            {
                Status = mapped,
                CharacterId = characterId,
                TargetId = targetId,
            };
        }

        private static string StateName(int value) => value switch
        {
            1 => "true",
            0 => "false",
            _ => "error",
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

        private static bool TryPositiveInt(JsonElement element, out int value)
        {
            value = 0;
            if (element.ValueKind != JsonValueKind.Number || !element.TryGetInt32(out int parsed) ||
                parsed <= 0)
                return false;
            if (!string.Equals(element.GetRawText(),
                    parsed.ToString(CultureInfo.InvariantCulture), StringComparison.Ordinal))
                return false;
            value = parsed;
            return true;
        }

        private static string PhaseName(DecisionsStatus status) => status switch
        {
            DecisionsStatus.Launcher => "launcher",
            DecisionsStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };

        private static string PhaseName(DecisionTakeStatus status) => status switch
        {
            DecisionTakeStatus.Launcher => "launcher",
            DecisionTakeStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };

        private static int ReadInt(byte[] buffer, int offset, int length)
        {
            if (offset < 0 || length < 4 || offset > length - 4) return 0;
            return BinaryPrimitives.ReadInt32LittleEndian(buffer.AsSpan(offset, 4));
        }

        private static bool TryReadString(byte[] buffer, int length, int offset, bool allowAbsent,
            out string value)
        {
            value = string.Empty;
            if (offset == -1 && allowAbsent) return true;
            if (offset < 0 || offset >= length) return false;
            int end = offset;
            while (end < length && buffer[end] != 0) ++end;
            if (end == length) return false;
            value = Encoding.UTF8.GetString(buffer, offset, end - offset);
            return true;
        }

        // -1 means the field is omitted (null); 0 and above must be a NUL-terminated string at
        // that offset (the empty string is a present, empty line list).
        private static bool TryReadOptionalString(byte[] buffer, int length, int offset,
            out string? value)
        {
            value = null;
            if (offset == -1) return true;
            if (offset < 0 || offset >= length) return false;
            int end = offset;
            while (end < length && buffer[end] != 0) ++end;
            if (end == length) return false;
            value = Encoding.UTF8.GetString(buffer, offset, end - offset);
            return true;
        }

        private static bool IsTrueToken(string text) =>
            string.Equals(text, "true", StringComparison.OrdinalIgnoreCase) || text == "1";

        private static bool IsFalseToken(string text) =>
            string.Equals(text, "false", StringComparison.OrdinalIgnoreCase) || text == "0";
    }
}
