using System;
using System.Collections.Generic;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/title/{id} and POST /game/title/{id}/building: a title's copied values and its buildings.</summary>
    internal static class GameTitleEndpoint
    {
        private const int HeaderBytes = 48;
        private const int InitialBuffer = 16 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;
        private const int MaxBuildings = 4096;

        private enum TitleStatus : byte
        {
            Ok = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            BufferTooSmall = 4,
            Unavailable = 5,
            NotFound = 6,
        }

        private enum TitleBuildingStatus : byte
        {
            Applied = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            TitleNotFound = 4,
            BuildingNotFound = 5,
            Engine = 6,
            Invalid = 7,
        }

        private sealed class TitleBuildingReply
        {
            public string Building { get; set; } = string.Empty;

            public bool Present { get; set; } = true;
        }

        private sealed class TitleReply
        {
            public bool Ok { get; set; } = true;

            public int Id { get; set; }

            public string Name { get; set; } = string.Empty;

            public int Tier { get; set; }

            public int? Holder { get; set; }

            public int Province { get; set; }

            public List<TitleBuildingReply> Buildings { get; set; } = new();
        }

        private sealed class TitleBuildingRequest
        {
            public JsonElement Building { get; set; }

            public JsonElement Add { get; set; }
        }

        private sealed class TitleBuildingWriteReply
        {
            public bool Ok { get; set; } = true;

            public int Id { get; set; }

            public string Building { get; set; } = string.Empty;

            public bool Add { get; set; }

            public bool Present { get; set; }
        }

        private sealed class TitleReadResult
        {
            public TitleStatus Status { get; init; }

            public int Id { get; init; }

            public string Name { get; init; } = string.Empty;

            public int Tier { get; init; }

            public int? Holder { get; init; }

            public int Province { get; init; }

            public List<TitleBuildingReply> Buildings { get; init; } = new();
        }

        private sealed class TitleBuildingResult
        {
            public TitleBuildingStatus Status { get; init; }

            public int TitleId { get; init; }

            public bool Present { get; init; }
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            if (!TryParseTarget(request, out int titleId, out bool capital, out string? error))
                return HttpResult.BadRequest(error ?? "title request is invalid");

            TitleReadResult read = await request
                .OnGameThread(() => ReadTitle(titleId, capital))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case TitleStatus.Ok:
                    break;
                case TitleStatus.Launcher:
                case TitleStatus.MainMenu:
                case TitleStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(read.Status)})");
                case TitleStatus.NotFound:
                    return HttpResult.NotFound(capital
                        ? "no capital holding for the active player"
                        : $"no live title with id {titleId}");
                case TitleStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the title summary is too large to read");
                case TitleStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the title could not be read: the engine is unavailable");
                default:
                    return HttpResult.Error("title read returned an unknown status");
            }

            return HttpResult.Ok(new TitleReply
            {
                Id = read.Id,
                Name = read.Name,
                Tier = read.Tier,
                Holder = read.Holder,
                Province = read.Province,
                Buildings = read.Buildings,
            });
        }

        internal static async Task<HttpResult> HandleBuildingAsync(HttpRequest request)
        {
            if (!TryParseTarget(request, out int titleId, out bool capital, out string? error))
                return HttpResult.BadRequest(error ?? "title request is invalid");

            TitleBuildingRequest? body = request.Body<TitleBuildingRequest>();
            if (body == null)
                return HttpResult.BadRequest("building and add are required");
            if (body.Building.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("building must be a string name");
            string building = body.Building.GetString()?.Trim() ?? string.Empty;
            if (building.Length == 0)
                return HttpResult.BadRequest("building is required");
            if (building.Length > 256)
                return HttpResult.BadRequest("building name is too long");
            if (body.Add.ValueKind != JsonValueKind.True && body.Add.ValueKind != JsonValueKind.False)
                return HttpResult.BadRequest("add must be true or false");
            bool add = body.Add.GetBoolean();

            TitleBuildingResult result = await request
                .OnGameThread(() => SetTitleBuilding(titleId, capital, building, add))
                .ConfigureAwait(false);
            switch (result.Status)
            {
                case TitleBuildingStatus.Applied:
                    return HttpResult.Ok(new TitleBuildingWriteReply
                    {
                        Id = result.TitleId,
                        Building = building,
                        Add = add,
                        Present = result.Present,
                    });
                case TitleBuildingStatus.Launcher:
                case TitleBuildingStatus.MainMenu:
                case TitleBuildingStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(result.Status)})");
                case TitleBuildingStatus.TitleNotFound:
                    return HttpResult.NotFound(capital
                        ? "no capital holding for the active player"
                        : $"no live title with id {titleId}");
                case TitleBuildingStatus.BuildingNotFound:
                    return HttpResult.NotFound($"no building named {building}");
                case TitleBuildingStatus.Engine:
                    return HttpResult.Unavailable(
                        $"building {building} could not be written: the engine is unavailable or refused the change");
                case TitleBuildingStatus.Invalid:
                    return HttpResult.BadRequest("the building request is invalid");
                default:
                    return HttpResult.Error("title building write returned an unknown status");
            }
        }

        private static bool TryParseTarget(HttpRequest request, out int titleId, out bool capital,
            out string? error)
        {
            titleId = 0;
            capital = false;
            error = null;
            string? capitalText = request.QueryValue("capital");
            bool capitalQuery = false;
            if (capitalText != null)
            {
                if (string.Equals(capitalText, "true", StringComparison.OrdinalIgnoreCase) ||
                    capitalText == "1")
                {
                    capitalQuery = true;
                }
                else if (string.Equals(capitalText, "false", StringComparison.OrdinalIgnoreCase) ||
                         capitalText == "0")
                {
                    capitalQuery = false;
                }
                else
                {
                    error = "capital must be true or false";
                    return false;
                }
            }
            string idText = request.RouteValue("id") ?? string.Empty;
            bool wantsCapital = capitalText != null
                ? capitalQuery
                : string.Equals(idText, "capital", StringComparison.OrdinalIgnoreCase);
            if (wantsCapital)
            {
                capital = true;
                return true;
            }
            if (!TryPositiveInt(idText, out titleId))
            {
                error = "title id must be a positive integer id or 'capital'";
                return false;
            }
            return true;
        }

        private static unsafe TitleReadResult ReadTitle(int titleId, bool capital)
        {
            var empty = new TitleReadResult { Status = TitleStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ReadTitle == null) return empty;

            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)TitleStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    status = table.ReadTitle(titleId, capital ? 1 : 0, (nint)pointer, buffer.Length,
                        &written);
                }
                if (status != (byte)TitleStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)TitleStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)TitleStatus.Ok)
            {
                TitleStatus mapped = status <= (byte)TitleStatus.NotFound
                    ? (TitleStatus)status
                    : TitleStatus.Unavailable;
                return new TitleReadResult { Status = mapped };
            }
            if (written < HeaderBytes || written > buffer.Length) return empty;

            try
            {
                fixed (byte* pointer = buffer)
                {
                    int version = ReadInt(pointer, 0, written);
                    int headerSize = ReadInt(pointer, 4, written);
                    if (version != 1 || headerSize != HeaderBytes) return empty;
                    int id = ReadInt(pointer, 8, written);
                    int tier = ReadInt(pointer, 12, written);
                    int holderId = ReadInt(pointer, 16, written);
                    int province = ReadInt(pointer, 20, written);
                    int buildingCount = ReadInt(pointer, 24, written);
                    int buildingsOffset = ReadInt(pointer, 28, written);
                    int nameOffset = ReadInt(pointer, 32, written);
                    if (buildingCount < 0 || buildingCount > MaxBuildings) return empty;
                    if (buildingCount > 0 &&
                        (buildingsOffset < HeaderBytes ||
                         buildingsOffset + buildingCount * sizeof(int) > written))
                        return empty;
                    string? name = ReadString(pointer, written, nameOffset);
                    var buildings = new List<TitleBuildingReply>(buildingCount);
                    for (int index = 0; index < buildingCount; ++index)
                    {
                        string? building = ReadString(pointer, written,
                            ReadInt(pointer, buildingsOffset + index * sizeof(int), written));
                        if (string.IsNullOrEmpty(building)) continue;
                        buildings.Add(new TitleBuildingReply
                        {
                            Building = building,
                            Present = true,
                        });
                    }
                    return new TitleReadResult
                    {
                        Status = TitleStatus.Ok,
                        Id = id,
                        Name = name ?? string.Empty,
                        Tier = tier,
                        Holder = holderId > 0 ? holderId : null,
                        Province = province,
                        Buildings = buildings,
                    };
                }
            }
            catch (AccessViolationException)
            {
                return empty;
            }
        }

        private static unsafe TitleBuildingResult SetTitleBuilding(int titleId, bool capital,
            string building, bool add)
        {
            var failed = new TitleBuildingResult { Status = TitleBuildingStatus.Engine };
            if (!Ck2NetRuntime.IsBound) return failed;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.SetTitleBuilding == null) return failed;

            byte[] utf8 = Encoding.UTF8.GetBytes(building + "\0");
            byte status;
            int resolvedTitleId = 0;
            int present = 0;
            fixed (byte* text = utf8)
            {
                status = table.SetTitleBuilding(titleId, capital ? 1 : 0, (nint)text, add ? 1 : 0,
                    &resolvedTitleId, &present);
            }
            TitleBuildingStatus mapped = status <= (byte)TitleBuildingStatus.Invalid
                ? (TitleBuildingStatus)status
                : TitleBuildingStatus.Engine;
            return new TitleBuildingResult
            {
                Status = mapped,
                TitleId = resolvedTitleId,
                Present = present != 0,
            };
        }

        private static string PhaseName(TitleStatus status) => status switch
        {
            TitleStatus.Launcher => "launcher",
            TitleStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };

        private static string PhaseName(TitleBuildingStatus status) => status switch
        {
            TitleBuildingStatus.Launcher => "launcher",
            TitleBuildingStatus.MainMenu => "mainMenu",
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
