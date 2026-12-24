using System;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/console: runs one console line through the engine's console executor on the game thread.</summary>
    internal static class GameConsoleEndpoint
    {
        private const int MaxCommandBytes = 512;
        // One call with the full output cap: native ConsoleCommand executes the line before it
        // formats the result, so retrying after BufferTooSmall would run the command twice.
        private const int OutputBufferBytes = 64 * 1024;

        private enum ConsoleStatus : byte
        {
            Ran = 0,
            Launcher = 1,
            MainMenu = 2,
            PhaseUnknown = 3,
            Rejected = 4,
            Unavailable = 5,
            Faulted = 6,
            Invalid = 7,
            BufferTooSmall = 8,
        }

        private sealed class ConsoleRequest
        {
            public JsonElement Command { get; set; }
        }

        private sealed class ConsoleResult
        {
            public ConsoleStatus Status { get; init; }

            public string Output { get; init; } = string.Empty;
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            ConsoleRequest? body = request.Body<ConsoleRequest>();
            if (body == null)
                return HttpResult.BadRequest("request body is required: {\"command\":\"...\"}");
            if (body.Command.ValueKind == JsonValueKind.Undefined ||
                body.Command.ValueKind == JsonValueKind.Null)
                return HttpResult.BadRequest("command is required");
            if (body.Command.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("command must be a string");
            string command = body.Command.GetString() ?? string.Empty;
            if (!TryValidate(command, out string? error))
                return HttpResult.BadRequest(error ?? "command is invalid");

            ConsoleResult result = await request
                .OnGameThread(() => RunConsole(command))
                .ConfigureAwait(false);
            switch (result.Status)
            {
                case ConsoleStatus.Ran:
                    return HttpResult.Ok(new { ok = true, command, output = result.Output });
                case ConsoleStatus.Rejected:
                    // The engine answered its own error text (Unknown command, Wrong number of
                    // arguments, ...): 200 with ok:false carries the console's message.
                    return HttpResult.Ok(new { ok = false, command, output = result.Output });
                case ConsoleStatus.Launcher:
                case ConsoleStatus.MainMenu:
                case ConsoleStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        $"the game is not in a loaded session (phase: {PhaseName(result.Status)})");
                case ConsoleStatus.Unavailable:
                case ConsoleStatus.Faulted:
                    return HttpResult.Unavailable(
                        "the console command could not be run: the console engine is unavailable");
                case ConsoleStatus.Invalid:
                    return HttpResult.BadRequest("the console request is invalid");
                case ConsoleStatus.BufferTooSmall:
                    return HttpResult.Unavailable("the console output is too large to read");
                default:
                    return HttpResult.Error("console returned an unknown status");
            }
        }

        private static bool TryValidate(string command, out string? error)
        {
            error = null;
            if (command.Length == 0 || command.Trim(' ').Length == 0)
            {
                error = "command is required";
                return false;
            }
            foreach (char c in command)
            {
                if (c < 0x20 || c > 0x7e)
                {
                    error = "command must be printable ASCII";
                    return false;
                }
            }
            if (command.Length > MaxCommandBytes)
            {
                error = "command is too long (max 512 bytes)";
                return false;
            }
            return true;
        }

        private static unsafe ConsoleResult RunConsole(string command)
        {
            var empty = new ConsoleResult { Status = ConsoleStatus.Unavailable };
            if (!Ck2NetRuntime.IsBound) return empty;
            Ck2NetRuntime.Table table = Ck2NetRuntime.Host;
            if (table.ConsoleCommand == null) return empty;

            byte[] commandBytes = Encoding.ASCII.GetBytes(command + "\0");
            byte[] buffer = new byte[OutputBufferBytes];
            int written = 0;
            byte status;
            fixed (byte* commandPointer = commandBytes)
            fixed (byte* pointer = buffer)
            {
                status = table.ConsoleCommand((nint)commandPointer, (nint)pointer,
                    buffer.Length, &written);
            }
            if (status == (byte)ConsoleStatus.BufferTooSmall)
                return new ConsoleResult { Status = ConsoleStatus.BufferTooSmall };
            if (status != (byte)ConsoleStatus.Ran && status != (byte)ConsoleStatus.Rejected)
            {
                ConsoleStatus mapped = status <= (byte)ConsoleStatus.Invalid
                    ? (ConsoleStatus)status
                    : ConsoleStatus.Unavailable;
                return new ConsoleResult { Status = mapped };
            }
            if (written < 0 || written >= buffer.Length) return empty;
            return new ConsoleResult
            {
                Status = (ConsoleStatus)status,
                Output = Encoding.UTF8.GetString(buffer, 0, written),
            };
        }

        private static string PhaseName(ConsoleStatus status) => status switch
        {
            ConsoleStatus.Launcher => "launcher",
            ConsoleStatus.MainMenu => "mainMenu",
            _ => "unknown",
        };
    }
}
