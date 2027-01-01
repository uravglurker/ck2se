using System;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.RegularExpressions;
using System.Text.Json;
using System.Text.Json.Serialization;
using System.Threading.Tasks;
using Ck2Net.Api;

namespace Ck2Net.Host
{
    /// <summary>POST /game/load: loads a save under the game's save games folder through the engine's own loader on the game thread.</summary>
    internal static class GameLoadEndpoint
    {
        // "save games/" + relative must stay well inside the core's 512-byte save path buffer.
        private const int MaxRelativeBytes = 240;
        private const string EnginePrefix = "save games/";

        private sealed class GameLoadRequest
        {
            public JsonElement Save { get; set; }
        }

        private sealed class GameLoadReply
        {
            public bool Ok { get; set; }

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public bool? Accepted { get; set; }

            public string Save { get; set; } = string.Empty;

            public string Phase { get; set; } = "unknown";

            [JsonIgnore(Condition = JsonIgnoreCondition.WhenWritingNull)]
            public string? Launch { get; set; }
        }

        internal static async Task<HttpResult> HandleAsync(HttpRequest request)
        {
            GameLoadRequest? body = request.Body<GameLoadRequest>();
            if (body == null)
                return HttpResult.BadRequest("request body is required: {\"save\":\"<name or path>\"}");
            if (body.Save.ValueKind != JsonValueKind.String)
                return HttpResult.BadRequest("save must be a string naming a save under the save games folder");
            string? raw = body.Save.GetString();
            if (string.IsNullOrEmpty(raw))
                return HttpResult.BadRequest("save is required");

            if (!TryResolveSavePath(raw, out string relative, out string pathError))
                return HttpResult.BadRequest(pathError);

            // The game's active user directory changes after the launcher Play (the mod user_dir
            // mount), so the save folder is read on the game thread per request, never cached.
            string saveDirectory = await request
                .OnGameThread(() => Ck2NetRuntime.ReadActiveSaveDirectory())
                .ConfigureAwait(false);
            if (saveDirectory.Length == 0)
                return HttpResult.Unavailable(
                    "the save games folder is unavailable: the game's active user directory did not resolve");

            string? absolute = CombineWithin(saveDirectory, relative);
            if (absolute == null)
                return HttpResult.BadRequest("save must be a path inside the save games folder");
            if (!IsReadableSaveFile(saveDirectory, relative, absolute))
                return HttpResult.NotFound($"no save file named '{raw}' under the save games folder");
            if (!TryReadSavePlayer(absolute, out int playerType, out int playerId))
                return HttpResult.Unavailable(
                    "the save file does not name a saved player character (player={id=...,type=...})");

            string enginePath = EnginePrefix + relative;
            // One game-thread job: LoadSave and, from mainMenu, ArmFrontendLaunch. The engine's
            // menu runs 0x140767550 and 0x14075DED0 in the same tick (0x14074FDA0#L3906-L3958,
            // #L4047); keeping both in one job means no frame runs with the loaded world and an
            // unarmed frontend.
            LoadAndArm result = await request
                .OnGameThread(() =>
                {
                    GameLoadResult load = Ck2NetRuntime.LoadSaveWithPlayer(enginePath, playerType, playerId);
                    ArmFrontendLaunchStatus arm = ArmFrontendLaunchStatus.Armed;
                    if (load.Status == GameLoadStatus.Loaded && load.Phase == 2)
                        arm = Ck2NetRuntime.ArmFrontendLaunch();
                    return new LoadAndArm(load, arm);
                })
                .ConfigureAwait(false);
            switch (result.Load.Status)
            {
                case GameLoadStatus.Loaded:
                    if (result.Load.Phase == 2)
                        return await CompleteMainMenuLoadAsync(request, enginePath, result.Arm)
                            .ConfigureAwait(false);
                    return HttpResult.Ok(new GameLoadReply
                    {
                        Ok = true,
                        Save = enginePath,
                        Phase = PhaseName(result.Load.Phase),
                    });
                case GameLoadStatus.Missing:
                    return HttpResult.NotFound($"no save file named '{raw}' under the save games folder");
                case GameLoadStatus.Launcher:
                    return HttpResult.Conflict(
                        "the game is not in a menu or a loaded session (phase: launcher)");
                case GameLoadStatus.PhaseUnknown:
                    return HttpResult.Conflict(
                        "the game is not in a menu or a loaded session (phase: unknown)");
                case GameLoadStatus.EngineUnavailable:
                case GameLoadStatus.Faulted:
                    return HttpResult.Unavailable(
                        $"save {enginePath} could not be loaded: the save engine is unavailable");
                case GameLoadStatus.PlayerUnavailable:
                    return HttpResult.Unavailable(
                        $"save {enginePath} was loaded but its saved player character could not be restored");
                case GameLoadStatus.RefusedInGame:
                    return HttpResult.Conflict(
                        "a save cannot be loaded while a game session is in progress (phase: inGame): " +
                        "the engine has no in-game load; the live session is unchanged");
                default:
                    return HttpResult.Error("game load returned an unknown status");
            }
        }

        private readonly struct LoadAndArm
        {
            internal LoadAndArm(GameLoadResult load, ArmFrontendLaunchStatus arm)
            {
                Load = load;
                Arm = arm;
            }

            internal GameLoadResult Load { get; }

            internal ArmFrontendLaunchStatus Arm { get; }
        }

        // How long the route waits for the frontend tick to reach inGame before answering 202
        // (launch pending). The loading-screen world load runs for minutes on a large mod set, so
        // an armed launch that has not reached inGame yet is still loading, not a failure.
        private const int LaunchWaitSeconds = 20;
        private static readonly TimeSpan LaunchWait =
            TestTimeoutScale.Scale(TimeSpan.FromSeconds(LaunchWaitSeconds));
        private static readonly TimeSpan LaunchPollInterval = TimeSpan.FromMilliseconds(15);

        // The menu's loader half ran into the world from mainMenu and the same game-thread job
        // already armed the frontend launch (the 0x14075DED0 tail: Launch session install,
        // frontend+0x328 = 0, frontend+0x1425 = 1). Wait for the next frontend tick's 0x140710A00
        // launch to create the session idler, so the route answers 200 only once status is inGame;
        // a launch still loading when the wait ends answers 202 with launch pending.
        private static async Task<HttpResult> CompleteMainMenuLoadAsync(HttpRequest request,
            string enginePath, ArmFrontendLaunchStatus arm)
        {
            switch (arm)
            {
                case ArmFrontendLaunchStatus.Armed:
                case ArmFrontendLaunchStatus.AlreadyLaunching:
                    break;
                case ArmFrontendLaunchStatus.NotMainMenu:
                    // Defensive: the arm runs in the same game-thread job right after the load,
                    // so the phase cannot change between the two.
                    return HttpResult.Conflict(
                        "the game is not in the main menu to start the loaded session");
                default:
                    // Loaded into the world, but the frontend launch could not be armed; the
                    // phase stays mainMenu and nothing claims an inGame session.
                    return HttpResult.Accepted(new GameLoadReply
                    {
                        Ok = true,
                        Accepted = true,
                        Save = enginePath,
                        Phase = "mainMenu",
                        Launch = "unavailable",
                    });
            }

            long deadline = Environment.TickCount64 + (long)LaunchWait.TotalMilliseconds;
            GamePhase lastPhase = GamePhase.MainMenu;
            while (true)
            {
                GameStatusSnapshot snapshot;
                try
                {
                    // Publishes each poll read, so the inGame snapshot that lets the route answer
                    // 200 is already the fallback for an immediate GET /game/status stalled by the
                    // load follow-up.
                    snapshot = await request
                        .OnGameThread(GameStatusEndpoint.ReadAndPublishOnGameThread,
                            TestTimeoutScale.Scale(TimeSpan.FromMilliseconds(250)))
                        .ConfigureAwait(false);
                }
                catch (GameThreadUnavailableException)
                {
                    // A slow frame (for example the loading-screen frame) can miss one 250 ms
                    // read; keep polling until the wait ends instead of failing at once.
                    if (Environment.TickCount64 >= deadline)
                        return LaunchPending(enginePath, lastPhase);
                    await Task.Delay(LaunchPollInterval).ConfigureAwait(false);
                    continue;
                }
                lastPhase = snapshot.Phase;
                if (snapshot.Phase == GamePhase.InGame)
                    return HttpResult.Ok(new GameLoadReply
                    {
                        Ok = true,
                        Save = enginePath,
                        Phase = "inGame",
                    });
                if (Environment.TickCount64 >= deadline)
                    return LaunchPending(enginePath, lastPhase);
                await Task.Delay(LaunchPollInterval).ConfigureAwait(false);
            }
        }

        // The save is loaded and the launch is armed; its frontend tick has not reached inGame
        // within the wait. The session starts on a later tick, so the route answers 202 (not an
        // error) and the caller polls GET /game/status for the inGame phase.
        private static HttpResult LaunchPending(string enginePath, GamePhase phase)
        {
            return HttpResult.Accepted(new GameLoadReply
            {
                Ok = true,
                Accepted = true,
                Save = enginePath,
                Phase = PhaseName((int)phase),
                Launch = "pending",
            });
        }

        // A save name or a path relative to the save games folder: "/" and "\\" both separate;
        // a leading "save games/" (the game's own relative prefix) is optional; ".ck2" is appended
        // when missing. Anything rooted, a colon, a control character or a "." / ".." segment is
        // refused before any file or game work.
        internal static bool TryResolveSavePath(string raw, out string relative, out string error)
        {
            relative = string.Empty;
            error = string.Empty;
            if (raw.Length == 0)
            {
                error = "save is required";
                return false;
            }
            if (raw[0] == '/' || raw[0] == '\\')
            {
                error = "save must be a path inside the save games folder";
                return false;
            }
            foreach (char c in raw)
            {
                if (c < 0x20 || c == 0x7f || c == ':' || c == '*' || c == '?' || c == '"' ||
                    c == '<' || c == '>' || c == '|')
                {
                    error = "save contains a character a save file name cannot hold";
                    return false;
                }
            }
            string normalized = raw.Replace('\\', '/');
            if (normalized.StartsWith(EnginePrefix, StringComparison.OrdinalIgnoreCase))
                normalized = normalized.Substring(EnginePrefix.Length);
            if (normalized.Length == 0)
            {
                error = "save is required";
                return false;
            }
            string[] segments = normalized.Split('/');
            for (int index = 0; index < segments.Length; ++index)
            {
                string segment = segments[index];
                if (segment.Length == 0 || segment == "." || segment == "..")
                {
                    error = "save must be a path inside the save games folder";
                    return false;
                }
                char last = segment[segment.Length - 1];
                if (last == '.' || last == ' ')
                {
                    error = "save must not end a path segment with a dot or a space";
                    return false;
                }
            }
            string rebuilt = string.Join("/", segments);
            if (!rebuilt.EndsWith(".ck2", StringComparison.OrdinalIgnoreCase))
                rebuilt += ".ck2";
            if (Encoding.UTF8.GetByteCount(rebuilt) > MaxRelativeBytes)
            {
                error = "save path is too long";
                return false;
            }
            relative = rebuilt;
            return true;
        }

        private static string? CombineWithin(string saveDirectory, string relative)
        {
            try
            {
                string root = Path.GetFullPath(saveDirectory);
                string separator = Path.DirectorySeparatorChar.ToString();
                if (!root.EndsWith(separator, StringComparison.Ordinal))
                    root += separator;
                string full = Path.GetFullPath(Path.Combine(root,
                    relative.Replace('/', Path.DirectorySeparatorChar)));
                if (!full.StartsWith(root, StringComparison.OrdinalIgnoreCase) || full.Length <= root.Length)
                    return null;
                return full;
            }
            catch (Exception)
            {
                return null;
            }
        }

        // A reparse point (symlink or junction) at any segment inside the save games folder is
        // refused, so the check cannot be steered outside it; the handle is read-only and shared
        // for readers only, then closed before the game-thread job re-checks and the engine opens
        // the path by name (the check-then-open window is documented in docs/ck2net-http.md).
        private static bool IsReadableSaveFile(string saveDirectory, string relative, string path)
        {
            try
            {
                string root = Path.GetFullPath(saveDirectory);
                string[] segments = relative.Split('/');
                string current = root;
                for (int index = 0; index < segments.Length - 1; ++index)
                {
                    current = Path.Combine(current, segments[index]);
                    FileAttributes folder = File.GetAttributes(current);
                    if ((folder & FileAttributes.Directory) == 0 ||
                        (folder & FileAttributes.ReparsePoint) != 0)
                        return false;
                }
                FileAttributes attributes = File.GetAttributes(path);
                if ((attributes & (FileAttributes.Directory | FileAttributes.ReparsePoint)) != 0)
                    return false;
                using var stream = new FileStream(path, FileMode.Open, FileAccess.Read,
                    FileShare.Read);
                return true;
            }
            catch (Exception)
            {
                return false;
            }
        }

        private const int HeaderProbeBytes = 8192;

        // The save's top-level player={ id=... type=... } block names the human character the
        // engine's menu Load restores through its set_controller command (0x14074FDA0#L3996-L4025).
        // Plain saves start with the CK2txt header; compressed saves carry the same header in the
        // meta entry. Only the first 8 KiB of the header are read on the HTTP thread.
        private static bool TryReadSavePlayer(string path, out int playerType, out int playerId)
        {
            playerType = 0;
            playerId = 0;
            try
            {
                byte[]? header = ReadHeaderProbe(path);
                if (header == null || header.Length == 0) return false;
                string text = Encoding.Latin1.GetString(header);
                Match block = Regex.Match(text,
                    @"(?im)^[ \t]*player[ \t]*=[ \t]*(?:\r?\n[ \t]*)?\{([^}]*)\}");
                if (!block.Success) return false;
                string body = block.Groups[1].Value;
                Match id = Regex.Match(body, @"\bid[ \t]*=[ \t]*(\d+)");
                Match type = Regex.Match(body, @"\btype[ \t]*=[ \t]*(\d+)");
                if (!id.Success || !type.Success) return false;
                if (!int.TryParse(id.Groups[1].Value, NumberStyles.None, CultureInfo.InvariantCulture,
                        out playerId) ||
                    !int.TryParse(type.Groups[1].Value, NumberStyles.None, CultureInfo.InvariantCulture,
                        out playerType))
                    return false;
                return playerType > 0 && playerId > 0;
            }
            catch (Exception)
            {
                return false;
            }
        }

        private static byte[]? ReadHeaderProbe(string path)
        {
            using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read);
            bool zip = false;
            if (stream.Length >= 2)
            {
                int first = stream.ReadByte();
                int second = stream.ReadByte();
                zip = first == 'P' && second == 'K';
                stream.Position = 0;
            }
            if (zip)
            {
                using var archive = new ZipArchive(stream, ZipArchiveMode.Read, true);
                ZipArchiveEntry? meta = null;
                foreach (var entry in archive.Entries)
                {
                    if (entry.FullName.Equals("meta", StringComparison.OrdinalIgnoreCase))
                    {
                        meta = entry;
                        break;
                    }
                }
                if (meta == null)
                {
                    foreach (var entry in archive.Entries)
                    {
                        if (entry.FullName.EndsWith(".ck2", StringComparison.OrdinalIgnoreCase))
                        {
                            meta = entry;
                            break;
                        }
                    }
                }
                if (meta == null) return null;
                using var entryStream = meta.Open();
                byte[] buffer = new byte[HeaderProbeBytes];
                int read = entryStream.Read(buffer, 0, buffer.Length);
                if (read <= 0) return null;
                byte[] result = new byte[read];
                Array.Copy(buffer, result, read);
                return result;
            }
            byte[] raw = new byte[HeaderProbeBytes];
            int count = stream.Read(raw, 0, raw.Length);
            if (count <= 0) return null;
            byte[] probe = new byte[count];
            Array.Copy(raw, probe, count);
            return probe;
        }

        private static string PhaseName(int phase) => phase switch
        {
            1 => "launcher",
            2 => "mainMenu",
            3 => "inGame",
            _ => "unknown",
        };
    }
}
