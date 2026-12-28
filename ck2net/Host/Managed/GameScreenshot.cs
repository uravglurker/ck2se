using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.Json;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/screenshot: captures the game's presented frame and writes a PNG at 720p, 1080p or native size.</summary>
    internal static class GameScreenshotEndpoint
    {
        private const int MaxPathUtf8Bytes = 512;
        private static readonly TimeSpan GameThreadWait =
            TestTimeoutScale.Scale(TimeSpan.FromMilliseconds(500));
        private static readonly TimeSpan PollWait =
            TestTimeoutScale.Scale(TimeSpan.FromMilliseconds(250));
        private static readonly int CaptureDeadlineMs = TestTimeoutScale.ScaleMilliseconds(3000);
        private const int PollIntervalMs = 15;
        private const string SaveFolderSuffix = "\\save games";

        private static readonly HashSet<string> ReservedNames = new(StringComparer.OrdinalIgnoreCase)
        {
            "CON", "PRN", "AUX", "NUL",
            "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
            "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
        };

        private sealed class ScreenshotRequest
        {
            public JsonElement Res { get; set; }

            public JsonElement Path { get; set; }
        }

        private sealed class ScreenshotReply
        {
            public bool Ok { get; set; }

            public string Res { get; set; } = string.Empty;

            public string Path { get; set; } = string.Empty;

            public int Width { get; set; }

            public int Height { get; set; }
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            ScreenshotRequest? body = request.Body<ScreenshotRequest>();
            if (body == null)
                return HttpResult.BadRequest(
                    "request body is required: {\"res\":\"720p\"|\"1080p\"|\"native\",\"path\":\"<file>.png\"}");
            if (body.Res.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("res must be a string: \"720p\", \"1080p\" or \"native\"");
            string? res = body.Res.GetString();
            int mode;
            switch (res)
            {
                case "720p":
                    mode = 1;
                    break;
                case "1080p":
                    mode = 2;
                    break;
                case "native":
                    mode = 0;
                    break;
                default:
                    return HttpResult.BadRequest("res must be \"720p\", \"1080p\" or \"native\"");
            }

            if (body.Path.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("path must be a string naming a .png file");
            string? rawPath = body.Path.GetString();
            if (string.IsNullOrEmpty(rawPath))
                return HttpResult.BadRequest("path is required");
            if (!TryValidatePath(rawPath, out bool absolute, out string normalized, out string pathError))
                return HttpResult.BadRequest(pathError);

            string installDir = GameInstallDirectory();
            string resolved;
            if (absolute)
            {
                if (!TryFullPath(normalized, out resolved))
                    return HttpResult.BadRequest("path is not a valid Windows file path");
                if (!IsLocalDrivePath(resolved))
                    return HttpResult.BadRequest("path must be an absolute local drive path");
                if (IsAtOrUnder(resolved, installDir))
                    return HttpResult.BadRequest("path must not be inside the game install directory");
            }
            else
            {
                string saveFolder;
                try
                {
                    saveFolder = await request
                        .OnGameThread(() => Ck2NetRuntime.ReadActiveSaveDirectory(), GameThreadWait)
                        .ConfigureAwait(false);
                }
                catch (GameThreadUnavailableException exception)
                {
                    // Already the 503 shape; name what the route was doing.
                    throw new GameThreadUnavailableException(
                        $"the active user directory did not resolve: {exception.Message}");
                }
                if (string.IsNullOrEmpty(saveFolder) ||
                    !saveFolder.EndsWith(SaveFolderSuffix, StringComparison.OrdinalIgnoreCase))
                    return HttpResult.Unavailable("the game's active user directory did not resolve");
                string userDir = saveFolder.Substring(0, saveFolder.Length - SaveFolderSuffix.Length)
                    .TrimEnd('\\', '/');
                if (userDir.Length == 0)
                    return HttpResult.Unavailable("the game's active user directory did not resolve");
                string screenshotRoot = Path.Combine(userDir, "Screenshots");
                if (!TryFullPath(Path.Combine(screenshotRoot, normalized), out resolved))
                    return HttpResult.BadRequest("path is not a valid Windows file path");
                if (!IsLocalDrivePath(resolved))
                    return HttpResult.BadRequest("path must resolve to an absolute local drive path");
                if (!IsAtOrUnder(resolved, screenshotRoot))
                    return HttpResult.BadRequest("path must stay inside the Screenshots folder");
                if (IsAtOrUnder(resolved, installDir))
                    return HttpResult.BadRequest("path must not be inside the game install directory");
            }

            int[] values = new int[Ck2NetRuntime.ScreenshotOutInts];
            byte startStatus = await request
                .OnGameThread(() => Ck2NetRuntime.CaptureScreenshotStart(mode, normalized, values),
                    GameThreadWait)
                .ConfigureAwait(false);
            switch (startStatus)
            {
                case Ck2NetRuntime.ScreenshotSubmitAccepted:
                    break;
                case Ck2NetRuntime.ScreenshotSubmitBusy:
                    return HttpResult.Conflict("another screenshot is in progress");
                case Ck2NetRuntime.ScreenshotSubmitInvalid:
                    return HttpResult.BadRequest("invalid screenshot request");
                case Ck2NetRuntime.ScreenshotSubmitPathRefused:
                    return HttpResult.BadRequest(
                        "screenshot path was refused (invalid destination, reparse point or game install)");
                case Ck2NetRuntime.ScreenshotSubmitRendererUnavailable:
                    return HttpResult.Unavailable("the renderer has not presented a frame yet");
                case Ck2NetRuntime.ScreenshotSubmitDeviceLost:
                    return HttpResult.Unavailable("the renderer is lost or resetting; retry");
                case Ck2NetRuntime.ScreenshotSubmitUserDirectoryUnavailable:
                    return HttpResult.Unavailable("the game's active user directory did not resolve");
                default:
                    return HttpResult.Error("the screenshot job returned an unknown submit status");
            }

            int jobId = values[0];
            long started = Stopwatch.GetTimestamp();
            long deadlineTicks = (long)(CaptureDeadlineMs / 1000.0 * Stopwatch.Frequency);
            try
            {
                while (true)
                {
                    long elapsedTicks = Stopwatch.GetTimestamp() - started;
                    if (elapsedTicks >= deadlineTicks)
                    {
                        request.CancellationToken.ThrowIfCancellationRequested();
                        await TryCancelAsync(request, jobId).ConfigureAwait(false);
                        return HttpResult.Unavailable(
                            "no frame was captured within 3 s; the capture was cancelled");
                    }

                    await Task.Delay(PollIntervalMs, request.CancellationToken).ConfigureAwait(false);
                    byte pollStatus = await request
                        .OnGameThread(() => Ck2NetRuntime.CaptureScreenshotPoll(jobId, values), PollWait)
                        .ConfigureAwait(false);
                    switch (pollStatus)
                    {
                        case Ck2NetRuntime.ScreenshotPollPending:
                            continue;
                        case Ck2NetRuntime.ScreenshotPollDone:
                            if (values[1] <= 0 || values[2] <= 0)
                                return HttpResult.Error("the screenshot job returned no image dimensions");
                            return HttpResult.Ok(new ScreenshotReply
                            {
                                Ok = true,
                                Res = res,
                                Path = resolved,
                                Width = values[1],
                                Height = values[2],
                            });
                        case Ck2NetRuntime.ScreenshotPollUnknownJob:
                            return HttpResult.Unavailable("the screenshot job is no longer active");
                        case Ck2NetRuntime.ScreenshotPollCaptureFailed:
                            return HttpResult.Error("the screenshot frame could not be captured");
                        case Ck2NetRuntime.ScreenshotPollWriteFailed:
                            return HttpResult.Error("screenshot was captured but could not be written");
                        case Ck2NetRuntime.ScreenshotPollPathRefused:
                            return HttpResult.BadRequest("screenshot path was refused");
                        case Ck2NetRuntime.ScreenshotPollDeviceLost:
                            return HttpResult.Unavailable("the renderer is lost or resetting; retry");
                        default:
                            return HttpResult.Error("the screenshot job returned an unknown poll status");
                    }
                }
            }
            catch (OperationCanceledException) when (request.CancellationToken.IsCancellationRequested)
            {
                Ck2NetRuntime.CaptureScreenshotCancel(jobId);
                throw;
            }
            catch (GameThreadUnavailableException)
            {
                Ck2NetRuntime.CaptureScreenshotCancel(jobId);
                throw;
            }
        }

        // The native cancel only touches the plugin job slot under its own lock (never the
        // renderer, engine or D3D), so it is safe to call directly when the game-thread path is
        // unavailable (stalled pump or aborted request); that keeps the single slot from wedging.
        private static async Task TryCancelAsync(HttpRequest request, int jobId)
        {
            bool ran = false;
            try
            {
                await request
                    .OnGameThread(() => Ck2NetRuntime.CaptureScreenshotCancel(jobId), PollWait)
                    .ConfigureAwait(false);
                ran = true;
            }
            catch (GameThreadUnavailableException)
            {
            }
            catch (OperationCanceledException)
            {
            }
            if (!ran)
                Ck2NetRuntime.CaptureScreenshotCancel(jobId);
        }

        // HTTP-thread syntax and containment validation: no filesystem or engine call, and the
        // request is refused before any game-thread work is queued.
        internal static bool TryValidatePath(string raw, out bool absolute, out string normalized,
            out string error)
        {
            absolute = false;
            normalized = string.Empty;
            error = string.Empty;
            if (raw.Length == 0)
            {
                error = "path is required";
                return false;
            }
            if (HasUnpairedSurrogate(raw) || Encoding.UTF8.GetByteCount(raw) > MaxPathUtf8Bytes)
            {
                error = "path is too long or not valid UTF-8";
                return false;
            }
            foreach (char c in raw)
            {
                if (c < 0x20 || c == 0x7f)
                {
                    error = "path contains a control character";
                    return false;
                }
                if (c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
                {
                    error = "path contains a character a Windows file path cannot hold";
                    return false;
                }
            }
            if (raw.Length <= 4 || !raw.EndsWith(".png", StringComparison.OrdinalIgnoreCase))
            {
                error = "path must end in .png";
                return false;
            }

            absolute = raw.Length >= 3 && IsAsciiLetter(raw[0]) && raw[1] == ':' &&
                       (raw[2] == '\\' || raw[2] == '/');
            if (!absolute)
            {
                if (raw[0] == '\\' || raw[0] == '/' || raw.Contains(':'))
                {
                    error = "path must be relative or an absolute local drive path ending in .png";
                    return false;
                }
            }
            else
            {
                for (int index = 2; index < raw.Length; ++index)
                {
                    if (raw[index] == ':')
                    {
                        error = "path contains a colon outside the drive prefix";
                        return false;
                    }
                }
            }

            normalized = raw.Replace('/', '\\');
            string work = absolute ? normalized.Substring(3) : normalized;
            if (work.Length == 0)
            {
                error = "path must name a .png file";
                return false;
            }
            string[] segments = work.Split('\\');
            foreach (string segment in segments)
            {
                if (segment.Length == 0)
                {
                    error = "path must not contain empty segments";
                    return false;
                }
                if (segment == "." || segment == "..")
                {
                    error = "path must not contain . or .. segments";
                    return false;
                }
                if (IsReservedDeviceName(segment))
                {
                    error = "path must not use a Windows reserved device name";
                    return false;
                }
            }
            return true;
        }

        private static bool IsAsciiLetter(char c) =>
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');

        private static bool HasUnpairedSurrogate(string text)
        {
            for (int index = 0; index < text.Length; ++index)
            {
                char c = text[index];
                if (char.IsHighSurrogate(c))
                {
                    if (index + 1 >= text.Length || !char.IsLowSurrogate(text[index + 1]))
                        return true;
                    ++index;
                }
                else if (char.IsLowSurrogate(c))
                {
                    return true;
                }
            }
            return false;
        }

        private static bool IsReservedDeviceName(string segment)
        {
            int dot = segment.IndexOf('.');
            string stem = (dot >= 0 ? segment.Substring(0, dot) : segment).TrimEnd(' ');
            return ReservedNames.Contains(stem);
        }

        private static bool TryFullPath(string path, out string full)
        {
            try
            {
                full = Path.GetFullPath(path);
                return full.Length > 0;
            }
            catch (Exception)
            {
                full = string.Empty;
                return false;
            }
        }

        private static bool IsLocalDrivePath(string path) =>
            path.Length >= 3 && IsAsciiLetter(path[0]) && path[1] == ':' &&
            (path[2] == '\\' || path[2] == '/');

        internal static string GameInstallDirectory()
        {
            try
            {
                string? executable = Environment.ProcessPath;
                if (!string.IsNullOrEmpty(executable))
                {
                    string? directory = Path.GetDirectoryName(executable);
                    if (!string.IsNullOrEmpty(directory))
                        return Path.GetFullPath(directory);
                }
            }
            catch (Exception)
            {
            }
            return string.Empty;
        }

        private static bool IsAtOrUnder(string path, string directory)
        {
            if (string.IsNullOrEmpty(directory))
                return false;
            string root = Path.GetFullPath(directory)
                .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            if (root.Length == 0)
                return false;
            string target = Path.GetFullPath(path)
                .TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            if (string.Equals(target, root, StringComparison.OrdinalIgnoreCase))
                return true;
            return target.StartsWith(root + Path.DirectorySeparatorChar,
                StringComparison.OrdinalIgnoreCase);
        }
    }
}
