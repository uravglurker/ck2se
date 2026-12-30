using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/content and GET /game/content/{kind}: the plugin registration manifest per mod and kind.</summary>
    internal static class GameContentEndpoint
    {
        private const int HeaderBytes = 32;
        private const int ModBytes = 24;
        private const int KindBytes = 32;
        private const int ItemBytes = 16;
        private const int RangeBytes = 16;
        private const int InitialBuffer = 64 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;
        private const int MaxMods = 1024;
        private const int MaxKinds = 128;
        private const int MaxItems = 65536;
        private const int MaxRanges = 4096;

        private static readonly string[] CanonicalKinds =
        {
            "events", "event_blocks", "decisions", "buildings", "event_modifiers",
            "opinion_modifiers", "minor_titles", "job_titles", "job_actions",
            "council_positions", "cb_types", "mercenaries", "culture_groups", "cultures",
            "religion_groups", "religions", "religion_modifiers",
            "religion_feature_groups", "religion_features", "law_groups", "laws",
            "governments", "retinue_subunits", "wonders", "wonder_upgrades", "trade_routes",
            "offmap_powers", "offmap_policies", "offmap_statuses", "artifacts", "bloodlines",
            "objectives", "execution_methods",
            "succession_voting", "council_voting",
            "game_rules", "nicknames",
            "defined_text",
            "traits", "on_actions", "namespaces",
        };

        private static readonly Dictionary<string, string> KindNames = CreateKindNames();

        private enum ContentStatus : byte
        {
            Ok = 0,
            BufferTooSmall = 4,
            Unavailable = 5,
            Invalid = 6,
        }

        private sealed class ContentItemSnapshot
        {
            public string Name { get; init; } = string.Empty;

            public int Id { get; init; } = -1;

            public int Stage { get; init; } = 1;
        }

        private sealed class ContentKindSnapshot
        {
            public string Kind { get; init; } = string.Empty;

            public int Declared { get; init; }

            public int Recorded { get; init; }

            public int Applied { get; init; }

            public int AppendState { get; init; }

            public List<ContentItemSnapshot> Items { get; init; } = new();
        }

        private sealed class ContentRangeSnapshot
        {
            public string Name { get; init; } = string.Empty;

            public int Base { get; init; }

            public int Next { get; init; }

            public int Kind { get; init; }
        }

        private sealed class ContentModSnapshot
        {
            public string Mod { get; init; } = string.Empty;

            public List<ContentKindSnapshot> Kinds { get; init; } = new();

            public List<ContentRangeSnapshot> Namespaces { get; init; } = new();
        }

        private sealed class ContentReadResult
        {
            public ContentStatus Status { get; init; }

            public bool Configured { get; init; }

            public bool AppendRan { get; init; }

            public bool EventIndexRebuildRan { get; init; }

            public bool EventIndexDirty { get; init; }

            public List<ContentModSnapshot> Mods { get; init; } = new();
        }

        private sealed class ContentItemReply
        {
            public string Name { get; set; } = string.Empty;

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public int? Id { get; set; }

            public string Stage { get; set; } = string.Empty;
        }

        private sealed class ContentKindReply
        {
            public string Kind { get; set; } = string.Empty;

            public int Declared { get; set; }

            public int Recorded { get; set; }

            public int Applied { get; set; }

            public string AppendState { get; set; } = string.Empty;

            public List<ContentItemReply> Items { get; set; } = new();
        }

        private sealed class ContentRangeReply
        {
            public string Name { get; set; } = string.Empty;

            public string Kind { get; set; } = string.Empty;

            public int Base { get; set; }

            public int Next { get; set; }
        }

        private sealed class ContentModReply
        {
            public string Mod { get; set; } = string.Empty;

            public List<ContentKindReply> Kinds { get; set; } = new();

            public List<ContentRangeReply> Namespaces { get; set; } = new();
        }

        private sealed class ContentReply
        {
            public bool Ok { get; set; } = true;

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Kind { get; set; }

            public bool Configured { get; set; }

            public bool AppendRan { get; set; }

            public bool EventIndexRebuildRan { get; set; }

            public bool EventIndexDirty { get; set; }

            public int ModCount { get; set; }

            public List<ContentModReply> Mods { get; set; } = new();
        }

        private static Dictionary<string, string> CreateKindNames()
        {
            var map = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            void Add(string canonical, string alias)
            {
                map[canonical] = canonical;
                map[alias] = canonical;
            }
            Add("events", "event");
            Add("event_blocks", "event_block");
            Add("decisions", "decision");
            Add("buildings", "building");
            Add("event_modifiers", "event_modifier");
            Add("opinion_modifiers", "opinion_modifier");
            Add("minor_titles", "minor_title");
            Add("job_titles", "job_title");
            Add("job_actions", "job_action");
            Add("council_positions", "council_position");
            Add("cb_types", "cb_type");
            Add("mercenaries", "mercenary");
            Add("culture_groups", "culture_group");
            Add("cultures", "culture");
            Add("religion_groups", "religion_group");
            Add("religions", "religion");
            Add("religion_modifiers", "religion_modifier");
            Add("religion_feature_groups", "religion_feature_group");
            Add("religion_features", "religion_feature");
            Add("law_groups", "law_group");
            Add("laws", "law");
            Add("governments", "government");
            Add("retinue_subunits", "retinue_subunit");
            Add("wonders", "wonder");
            Add("wonder_upgrades", "wonder_upgrade");
            Add("trade_routes", "trade_route");
            Add("offmap_powers", "offmap_power");
            Add("offmap_policies", "offmap_policy");
            Add("offmap_statuses", "offmap_status");
            Add("artifacts", "artifact");
            Add("bloodlines", "bloodline");
            Add("objectives", "objective");
            Add("execution_methods", "execution_method");
            Add("council_voting", "council_voting");
            Add("succession_voting", "succession_voting");
            Add("game_rules", "game_rule");
            Add("nicknames", "nickname");
            Add("defined_text", "defined_text");
            Add("traits", "trait");
            Add("on_actions", "on_action");
            Add("namespaces", "namespace");
            return map;
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            string? requested = request.RouteValue("kind");
            if (requested == null) requested = request.QueryValue("kind");
            string? kind = null;
            if (requested != null)
            {
                if (!KindNames.TryGetValue(requested, out string? canonical))
                    return HttpResult.BadRequest(
                        "kind must be one of " + string.Join(", ", CanonicalKinds));
                kind = canonical;
            }

            ContentReadResult read = await request
                .OnGameThread(() => ReadContent(kind))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case ContentStatus.Ok:
                    break;
                case ContentStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the content manifest is too large to read");
                case ContentStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the content manifest could not be read: the plugin is unavailable");
                case ContentStatus.Invalid:
                    return HttpResult.BadRequest(
                        "kind must be one of " + string.Join(", ", CanonicalKinds));
                default:
                    return HttpResult.Error("content manifest returned an unknown status");
            }

            var reply = new ContentReply
            {
                Kind = kind,
                Configured = read.Configured,
                AppendRan = read.AppendRan,
                EventIndexRebuildRan = read.EventIndexRebuildRan,
                EventIndexDirty = read.EventIndexDirty,
                ModCount = read.Mods.Count,
            };
            foreach (ContentModSnapshot mod in read.Mods)
            {
                var modReply = new ContentModReply { Mod = mod.Mod };
                foreach (ContentKindSnapshot contentKind in mod.Kinds)
                {
                    var kindReply = new ContentKindReply
                    {
                        Kind = contentKind.Kind,
                        Declared = contentKind.Declared,
                        Recorded = contentKind.Recorded,
                        Applied = contentKind.Applied,
                        AppendState = AppendStateName(contentKind.AppendState),
                    };
                    foreach (ContentItemSnapshot item in contentKind.Items)
                    {
                        kindReply.Items.Add(new ContentItemReply
                        {
                            Name = item.Name,
                            Id = item.Id >= 0 ? item.Id : null,
                            Stage = StageName(item.Stage),
                        });
                    }
                    modReply.Kinds.Add(kindReply);
                }
                foreach (ContentRangeSnapshot range in mod.Namespaces)
                {
                    modReply.Namespaces.Add(new ContentRangeReply
                    {
                        Name = range.Name,
                        Kind = RangeKindName(range.Kind),
                        Base = range.Base,
                        Next = range.Next,
                    });
                }
                reply.Mods.Add(modReply);
            }
            return HttpResult.Ok(reply);
        }

        private static unsafe ContentReadResult ReadContent(string? kind)
        {
            var empty = new ContentReadResult { Status = ContentStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ReadContent == null) return empty;

            byte[]? kindBytes = kind != null ? Encoding.UTF8.GetBytes(kind + "\0") : null;
            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)ContentStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    if (kindBytes == null)
                    {
                        status = table.ReadContent(0, (nint)pointer, buffer.Length, &written);
                    }
                    else
                    {
                        fixed (byte* kindPointer = kindBytes)
                        {
                            status = table.ReadContent((nint)kindPointer, (nint)pointer,
                                buffer.Length, &written);
                        }
                    }
                }
                if (status != (byte)ContentStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)ContentStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)ContentStatus.Ok)
            {
                ContentStatus mapped = status switch
                {
                    (byte)ContentStatus.BufferTooSmall => ContentStatus.BufferTooSmall,
                    (byte)ContentStatus.Invalid => ContentStatus.Invalid,
                    _ => ContentStatus.Unavailable,
                };
                return new ContentReadResult { Status = mapped };
            }
            if (written < HeaderBytes || written > buffer.Length) return empty;

            try
            {
                fixed (byte* pointer = buffer)
                {
                    int version = ReadInt(pointer, 0, written);
                    int headerSize = ReadInt(pointer, 4, written);
                    int modCount = ReadInt(pointer, 8, written);
                    int modsOffset = ReadInt(pointer, 12, written);
                    if (version != 1 || headerSize != HeaderBytes || modCount < 0 ||
                        modCount > MaxMods || modsOffset < HeaderBytes || modsOffset > written ||
                        (long)modsOffset + (long)modCount * ModBytes > written)
                        return empty;

                    var mods = new List<ContentModSnapshot>(modCount);
                    for (int modIndex = 0; modIndex < modCount; ++modIndex)
                    {
                        int at = modsOffset + modIndex * ModBytes;
                        string modName = ReadString(pointer, written, ReadInt(pointer, at, written))
                                         ?? string.Empty;
                        int kindCount = ReadInt(pointer, at + 4, written);
                        int kindsOffset = ReadInt(pointer, at + 8, written);
                        int rangeCount = ReadInt(pointer, at + 12, written);
                        int rangesOffset = ReadInt(pointer, at + 16, written);
                        if (kindCount < 0 || kindCount > MaxKinds || rangeCount < 0 ||
                            rangeCount > MaxRanges)
                            return empty;
                        if (kindCount > 0 &&
                            (kindsOffset < HeaderBytes || kindsOffset > written ||
                             (long)kindsOffset + (long)kindCount * KindBytes > written))
                            return empty;
                        if (rangeCount > 0 &&
                            (rangesOffset < HeaderBytes || rangesOffset > written ||
                             (long)rangesOffset + (long)rangeCount * RangeBytes > written))
                            return empty;

                        var kinds = new List<ContentKindSnapshot>(kindCount);
                        for (int kindIndex = 0; kindIndex < kindCount; ++kindIndex)
                        {
                            int kindAt = kindsOffset + kindIndex * KindBytes;
                            int itemCount = ReadInt(pointer, kindAt + 16, written);
                            int itemsOffset = ReadInt(pointer, kindAt + 20, written);
                            if (itemCount < 0 || itemCount > MaxItems) return empty;
                            if (itemCount > 0 &&
                                (itemsOffset < HeaderBytes || itemsOffset > written ||
                                 (long)itemsOffset + (long)itemCount * ItemBytes > written))
                                return empty;
                            var items = new List<ContentItemSnapshot>(itemCount);
                            for (int itemIndex = 0; itemIndex < itemCount; ++itemIndex)
                            {
                                int itemAt = itemsOffset + itemIndex * ItemBytes;
                                items.Add(new ContentItemSnapshot
                                {
                                    Name = ReadString(pointer, written,
                                               ReadInt(pointer, itemAt, written)) ?? string.Empty,
                                    Id = ReadInt(pointer, itemAt + 4, written),
                                    Stage = ReadInt(pointer, itemAt + 8, written),
                                });
                            }
                            kinds.Add(new ContentKindSnapshot
                            {
                                Kind = ReadString(pointer, written,
                                           ReadInt(pointer, kindAt, written)) ?? string.Empty,
                                Declared = ReadInt(pointer, kindAt + 4, written),
                                Recorded = ReadInt(pointer, kindAt + 8, written),
                                Applied = ReadInt(pointer, kindAt + 12, written),
                                AppendState = ReadInt(pointer, kindAt + 24, written),
                                Items = items,
                            });
                        }

                        var ranges = new List<ContentRangeSnapshot>(rangeCount);
                        for (int rangeIndex = 0; rangeIndex < rangeCount; ++rangeIndex)
                        {
                            int rangeAt = rangesOffset + rangeIndex * RangeBytes;
                            ranges.Add(new ContentRangeSnapshot
                            {
                                Name = ReadString(pointer, written,
                                           ReadInt(pointer, rangeAt, written)) ?? string.Empty,
                                Base = ReadInt(pointer, rangeAt + 4, written),
                                Next = ReadInt(pointer, rangeAt + 8, written),
                                Kind = ReadInt(pointer, rangeAt + 12, written),
                            });
                        }

                        mods.Add(new ContentModSnapshot
                        {
                            Mod = modName,
                            Kinds = kinds,
                            Namespaces = ranges,
                        });
                    }
                    return new ContentReadResult
                    {
                        Status = ContentStatus.Ok,
                        Configured = ReadInt(pointer, 16, written) != 0,
                        AppendRan = ReadInt(pointer, 20, written) != 0,
                        EventIndexRebuildRan = ReadInt(pointer, 24, written) != 0,
                        EventIndexDirty = ReadInt(pointer, 28, written) != 0,
                        Mods = mods,
                    };
                }
            }
            catch (AccessViolationException)
            {
                return empty;
            }
        }

        private static string StageName(int stage) => stage switch
        {
            1 => "declared",
            2 => "recorded",
            3 => "applied",
            _ => "unknown",
        };

        private static string AppendStateName(int state) => state switch
        {
            0 => "not_applicable",
            1 => "not_run",
            2 => "appended",
            3 => "refused",
            4 => "partial",
            5 => "none",
            _ => "unknown",
        };

        private static string RangeKindName(int kind) => kind switch
        {
            1 => "namespace",
            2 => "event_block",
            _ => "unknown",
        };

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
