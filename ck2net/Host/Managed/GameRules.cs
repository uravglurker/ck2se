using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/gamerules and GET /game/gamerules/{name}: game-rule values and options.</summary>
    internal static class GameRulesEndpoint
    {
        private const int HeaderBytes = 24;
        private const int RuleBytes = 48;
        private const int OptionBytes = 24;
        private const int InitialBuffer = 16 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;
        private const int MaxRules = 4096;
        private const int MaxOptions = 1024;
        private const int MaxNameLength = 256;

        private enum RulesStatus : byte
        {
            Ok = 0,
            BufferTooSmall = 4,
            Unavailable = 5,
            Invalid = 6,
            NotFound = 7,
        }

        private sealed class RuleOptionReply
        {
            public int Index { get; set; }

            public string Name { get; set; } = string.Empty;

            public int Id { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Text { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Desc { get; set; }

            public bool Achievements { get; set; }

            public bool AltStartAchievements { get; set; }
        }

        private sealed class RuleReply
        {
            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public bool? Ok { get; set; }

            public string Name { get; set; } = string.Empty;

            public int RuleId { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Title { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Dlc { get; set; }

            public bool Active { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Value { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? ValueId { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? ValueIndex { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? ValueText { get; set; }

            public List<RuleOptionReply> Options { get; set; } = new();
        }

        private sealed class RulesReply
        {
            public bool Ok { get; set; } = true;

            public int Count { get; set; }

            public List<RuleReply> Rules { get; set; } = new();
        }

        private sealed class RuleOptionSnapshot
        {
            public int Index { get; init; }

            public string Name { get; init; } = string.Empty;

            public int Id { get; init; }

            public string? Text { get; init; }

            public string? Desc { get; init; }

            public bool Achievements { get; init; }

            public bool AltStartAchievements { get; init; }
        }

        private sealed class RuleSnapshot
        {
            public string Name { get; init; } = string.Empty;

            public int RuleId { get; init; }

            public string? Title { get; init; }

            public string? Dlc { get; init; }

            public bool Active { get; init; }

            public string? Value { get; init; }

            public int? ValueId { get; init; }

            public int? ValueIndex { get; init; }

            public string? ValueText { get; init; }

            public List<RuleOptionSnapshot> Options { get; init; } = new();
        }

        private sealed class RulesReadResult
        {
            public RulesStatus Status { get; init; }

            public List<RuleSnapshot> Rules { get; init; } = new();
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            string? requested = request.RouteValue("name");
            if (requested == null) requested = request.QueryValue("name");
            string? name = null;
            if (!string.IsNullOrEmpty(requested))
            {
                if (!IsValidRuleName(requested))
                    return HttpResult.BadRequest(
                        $"rule name must be 1 to {MaxNameLength} printable characters");
                name = requested;
            }

            RulesReadResult read = await request
                .OnGameThread(() => ReadGameRules(name))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case RulesStatus.Ok:
                    break;
                case RulesStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the game rules are too large to read");
                case RulesStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "game rules could not be read: the engine is unavailable");
                case RulesStatus.Invalid:
                    return HttpResult.BadRequest("the game rule request is invalid");
                case RulesStatus.NotFound:
                    return HttpResult.NotFound($"no game rule named {name}");
                default:
                    return HttpResult.Error("game rules returned an unknown status");
            }

            if (name != null)
            {
                if (read.Rules.Count == 0)
                    return HttpResult.NotFound($"no game rule named {name}");
                RuleReply rule = ToReply(read.Rules[0]);
                rule.Ok = true;
                return HttpResult.Ok(rule);
            }

            var reply = new RulesReply { Count = read.Rules.Count };
            foreach (RuleSnapshot snapshot in read.Rules)
                reply.Rules.Add(ToReply(snapshot));
            return HttpResult.Ok(reply);
        }

        private static RuleReply ToReply(RuleSnapshot snapshot)
        {
            var reply = new RuleReply
            {
                Name = snapshot.Name,
                RuleId = snapshot.RuleId,
                Title = snapshot.Title,
                Dlc = snapshot.Dlc,
                Active = snapshot.Active,
                Value = snapshot.Value,
                ValueId = snapshot.ValueId,
                ValueIndex = snapshot.ValueIndex,
                ValueText = snapshot.ValueText,
            };
            foreach (RuleOptionSnapshot option in snapshot.Options)
            {
                reply.Options.Add(new RuleOptionReply
                {
                    Index = option.Index,
                    Name = option.Name,
                    Id = option.Id,
                    Text = option.Text,
                    Desc = option.Desc,
                    Achievements = option.Achievements,
                    AltStartAchievements = option.AltStartAchievements,
                });
            }
            return reply;
        }

        private static bool IsValidRuleName(string name)
        {
            if (name.Length == 0 || Encoding.UTF8.GetByteCount(name) > MaxNameLength) return false;
            foreach (char c in name)
            {
                if (c <= 0x20 || c >= 0x7f || c == '/' || c == '\\') return false;
            }
            return true;
        }

        private static unsafe RulesReadResult ReadGameRules(string? name)
        {
            var empty = new RulesReadResult { Status = RulesStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ReadGameRules == null) return empty;

            byte[]? nameBytes = name != null ? Encoding.UTF8.GetBytes(name + "\0") : null;
            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)RulesStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    if (nameBytes == null)
                    {
                        status = table.ReadGameRules(0, (nint)pointer, buffer.Length, &written);
                    }
                    else
                    {
                        fixed (byte* namePointer = nameBytes)
                        {
                            status = table.ReadGameRules((nint)namePointer, (nint)pointer,
                                buffer.Length, &written);
                        }
                    }
                }
                if (status != (byte)RulesStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)RulesStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)RulesStatus.Ok)
            {
                RulesStatus mapped = status switch
                {
                    (byte)RulesStatus.BufferTooSmall => RulesStatus.BufferTooSmall,
                    (byte)RulesStatus.Invalid => RulesStatus.Invalid,
                    (byte)RulesStatus.NotFound => RulesStatus.NotFound,
                    _ => RulesStatus.Unavailable,
                };
                return new RulesReadResult { Status = mapped };
            }
            if (written < HeaderBytes || written > buffer.Length) return empty;

            try
            {
                fixed (byte* pointer = buffer)
                {
                    int version = ReadInt(pointer, 0, written);
                    int headerSize = ReadInt(pointer, 4, written);
                    int ruleRecordSize = ReadInt(pointer, 8, written);
                    int optionRecordSize = ReadInt(pointer, 12, written);
                    int ruleCount = ReadInt(pointer, 16, written);
                    int rulesOffset = ReadInt(pointer, 20, written);
                    if (version != 1 || headerSize != HeaderBytes || ruleRecordSize != RuleBytes ||
                        optionRecordSize != OptionBytes || ruleCount < 0 || ruleCount > MaxRules ||
                        rulesOffset < HeaderBytes || rulesOffset > written ||
                        (long)rulesOffset + (long)ruleCount * RuleBytes > written)
                        return empty;

                    var rules = new List<RuleSnapshot>(ruleCount);
                    for (int ruleIndex = 0; ruleIndex < ruleCount; ++ruleIndex)
                    {
                        int at = rulesOffset + ruleIndex * RuleBytes;
                        string ruleName =
                            ReadString(pointer, written, ReadInt(pointer, at + 0, written))
                            ?? string.Empty;
                        int ruleId = ReadInt(pointer, at + 4, written);
                        string? title =
                            ReadString(pointer, written, ReadInt(pointer, at + 8, written));
                        string? dlc =
                            ReadString(pointer, written, ReadInt(pointer, at + 12, written));
                        int valueId = ReadInt(pointer, at + 16, written);
                        int valueIndex = ReadInt(pointer, at + 20, written);
                        string? valueName =
                            ReadString(pointer, written, ReadInt(pointer, at + 24, written));
                        string? valueText =
                            ReadString(pointer, written, ReadInt(pointer, at + 28, written));
                        int optionCount = ReadInt(pointer, at + 32, written);
                        int optionsOffset = ReadInt(pointer, at + 36, written);
                        bool active = ReadInt(pointer, at + 40, written) != 0;
                        if (optionCount < 0 || optionCount > MaxOptions) return empty;
                        if (optionCount > 0 &&
                            (optionsOffset < HeaderBytes || optionsOffset > written ||
                             (long)optionsOffset + (long)optionCount * OptionBytes > written))
                            return empty;

                        var options = new List<RuleOptionSnapshot>(optionCount);
                        for (int optionIndex = 0; optionIndex < optionCount; ++optionIndex)
                        {
                            int optionAt = optionsOffset + optionIndex * OptionBytes;
                            int optionId = ReadInt(pointer, optionAt + 0, written);
                            string optionName =
                                ReadString(pointer, written, ReadInt(pointer, optionAt + 4, written))
                                ?? string.Empty;
                            string? optionText =
                                ReadString(pointer, written, ReadInt(pointer, optionAt + 8, written));
                            string? optionDesc =
                                ReadString(pointer, written, ReadInt(pointer, optionAt + 12, written));
                            byte achievements = (byte)ReadInt(pointer, optionAt + 16, written);
                            byte altAchievements = (byte)ReadInt(pointer, optionAt + 17, written);
                            options.Add(new RuleOptionSnapshot
                            {
                                Index = optionIndex,
                                Name = optionName,
                                Id = optionId,
                                Text = optionText,
                                Desc = optionDesc,
                                Achievements = achievements != 0,
                                AltStartAchievements = altAchievements != 0,
                            });
                        }

                        rules.Add(new RuleSnapshot
                        {
                            Name = ruleName,
                            RuleId = ruleId,
                            Title = string.IsNullOrEmpty(title) ? null : title,
                            Dlc = string.IsNullOrEmpty(dlc) ? null : dlc,
                            Active = active,
                            Value = string.IsNullOrEmpty(valueName) ? null : valueName,
                            ValueId = valueId >= 0 ? valueId : null,
                            ValueIndex = valueIndex >= 0 ? valueIndex : null,
                            ValueText = string.IsNullOrEmpty(valueText) ? null : valueText,
                            Options = options,
                        });
                    }
                    return new RulesReadResult { Status = RulesStatus.Ok, Rules = rules };
                }
            }
            catch (AccessViolationException)
            {
                return empty;
            }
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
