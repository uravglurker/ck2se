using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>GET /game/dlc and GET /game/dlc/{name}: the engine DLC list and HasDlc answers.</summary>
    internal static class GameDlcEndpoint
    {
        private const int HeaderBytes = 20;
        private const int RecordBytes = 12;
        private const int InitialBuffer = 8 * 1024;
        private const int MaxBuffer = 8 * 1024 * 1024;
        private const int MaxDlc = 1024;
        private const int MaxNameLength = 256;

        private enum DlcStatus : byte
        {
            Ok = 0,
            BufferTooSmall = 4,
            Unavailable = 5,
            Invalid = 6,
            NotFound = 7,
        }

        private sealed class DlcEntryReply
        {
            public string Name { get; set; } = string.Empty;

            public bool Active { get; set; }
        }

        private sealed class DlcSingleReply
        {
            public bool Ok { get; set; } = true;

            public string Name { get; set; } = string.Empty;

            public string Dlc { get; set; } = string.Empty;

            public bool Active { get; set; }
        }

        private sealed class DlcListReply
        {
            public bool Ok { get; set; } = true;

            public int Count { get; set; }

            public int ActiveCount { get; set; }

            public List<DlcEntryReply> Dlc { get; set; } = new();
        }

        private sealed class DlcSnapshot
        {
            public string Name { get; init; } = string.Empty;

            public bool Active { get; init; }
        }

        private sealed class DlcReadResult
        {
            public DlcStatus Status { get; init; }

            public List<DlcSnapshot> Entries { get; init; } = new();
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            string? requested = request.RouteValue("name");
            if (requested == null) requested = request.QueryValue("name");
            string? name = null;
            if (!string.IsNullOrEmpty(requested))
            {
                if (!IsValidDlcName(requested))
                    return HttpResult.BadRequest(
                        $"dlc name must be 1 to {MaxNameLength} printable characters");
                name = requested;
            }

            DlcReadResult read = await request
                .OnGameThread(() => ReadDlc(name))
                .ConfigureAwait(false);
            switch (read.Status)
            {
                case DlcStatus.Ok:
                    break;
                case DlcStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the DLC list is too large to read");
                case DlcStatus.Unavailable:
                    return HttpResult.Unavailable(
                        "the DLC list could not be read: the engine is unavailable");
                case DlcStatus.Invalid:
                    return HttpResult.BadRequest("the DLC request is invalid");
                case DlcStatus.NotFound:
                    return HttpResult.NotFound($"no DLC named {name}");
                default:
                    return HttpResult.Error("the DLC read returned an unknown status");
            }

            if (name != null)
            {
                if (read.Entries.Count == 0)
                    return HttpResult.NotFound($"no DLC named {name}");
                return HttpResult.Ok(new DlcSingleReply
                {
                    Name = name,
                    Dlc = read.Entries[0].Name,
                    Active = read.Entries[0].Active,
                });
            }

            var reply = new DlcListReply { Count = read.Entries.Count };
            foreach (DlcSnapshot entry in read.Entries)
            {
                reply.Dlc.Add(new DlcEntryReply { Name = entry.Name, Active = entry.Active });
                if (entry.Active) ++reply.ActiveCount;
            }
            return HttpResult.Ok(reply);
        }

        private static bool IsValidDlcName(string name)
        {
            if (name.Length == 0 || Encoding.UTF8.GetByteCount(name) > MaxNameLength) return false;
            foreach (char c in name)
            {
                if (c < 0x20 || c == 0x7f) return false;
            }
            return true;
        }

        private static unsafe DlcReadResult ReadDlc(string? name)
        {
            var empty = new DlcReadResult { Status = DlcStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ReadDlc == null) return empty;

            byte[]? nameBytes = name != null ? Encoding.UTF8.GetBytes(name + "\0") : null;
            byte[] buffer = new byte[InitialBuffer];
            byte status = (byte)DlcStatus.Unavailable;
            int written = 0;
            while (true)
            {
                written = 0;
                fixed (byte* pointer = buffer)
                {
                    if (nameBytes == null)
                    {
                        status = table.ReadDlc(0, (nint)pointer, buffer.Length, &written);
                    }
                    else
                    {
                        fixed (byte* namePointer = nameBytes)
                        {
                            status = table.ReadDlc((nint)namePointer, (nint)pointer, buffer.Length,
                                &written);
                        }
                    }
                }
                if (status != (byte)DlcStatus.BufferTooSmall) break;
                // Grow with 25% headroom: a payload can vary between reads, so retrying at the
                // reported size can miss again. written <= buffer.Length means no progress.
                if (written <= buffer.Length || written > MaxBuffer)
                {
                    status = (byte)DlcStatus.BufferTooSmall;
                    break;
                }
                long grown = (long)written + written / 4;
                if (grown > MaxBuffer) grown = MaxBuffer;
                buffer = new byte[(int)grown];
            }
            if (status != (byte)DlcStatus.Ok)
            {
                DlcStatus mapped = status switch
                {
                    (byte)DlcStatus.BufferTooSmall => DlcStatus.BufferTooSmall,
                    (byte)DlcStatus.Invalid => DlcStatus.Invalid,
                    (byte)DlcStatus.NotFound => DlcStatus.NotFound,
                    _ => DlcStatus.Unavailable,
                };
                return new DlcReadResult { Status = mapped };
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
                        count < 0 || count > MaxDlc || recordsOffset < HeaderBytes ||
                        recordsOffset > written ||
                        (long)recordsOffset + (long)count * RecordBytes > written)
                        return empty;

                    var entries = new List<DlcSnapshot>(count);
                    for (int index = 0; index < count; ++index)
                    {
                        int at = recordsOffset + index * RecordBytes;
                        string entryName =
                            ReadString(pointer, written, ReadInt(pointer, at + 0, written))
                            ?? string.Empty;
                        bool active = ReadInt(pointer, at + 4, written) != 0;
                        entries.Add(new DlcSnapshot { Name = entryName, Active = active });
                    }
                    return new DlcReadResult { Status = DlcStatus.Ok, Entries = entries };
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
