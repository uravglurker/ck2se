using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private static string ResolveTierCPath(string raw)
    {
        return Path.GetFullPath(ConfigPaths.Expand(raw));
    }

    public void TamperAlVerb()
    {
        string mode = string.IsNullOrEmpty(Options.Mode) ? "badsha" : Options.Mode;
        string source = string.IsNullOrEmpty(Options.Source)
            ? PathOf("ck2al", "dist", "ck2al-3-3-3-0.bin")
            : ResolveTierCPath(Options.Source);
        string dest = string.IsNullOrEmpty(Options.Dest)
            ? PathOf("dist", "ck2al-3-3-3-0.bin")
            : ResolveTierCPath(Options.Dest);

        if (mode == "remove")
        {
            if (DryRun)
            {
                WriteLine($"[build] dry-run tamper-al: would remove {dest}");
                return;
            }

            if (File.Exists(dest))
            {
                File.Delete(dest);
            }

            WriteLine($"removed {dest}");
            return;
        }

        if (!File.Exists(source))
        {
            throw new BuildException($"source library not found: {source}");
        }

        byte[] bytes = TamperAlRules.Tamper(File.ReadAllBytes(source), mode);
        if (DryRun)
        {
            WriteLine($"[build] dry-run tamper-al: would write {dest} ({bytes.Length} bytes, mode {mode})");
            return;
        }

        File.WriteAllBytes(dest, bytes);
        string hash = Convert.ToHexString(SHA256.HashData(bytes));
        WriteLine($"wrote {dest} ({bytes.Length} bytes, mode {mode}, sha256 {hash})");
    }

    private static string ProcessNameFromGame(string raw, string fallback)
    {
        if (string.IsNullOrWhiteSpace(raw))
        {
            return fallback;
        }

        string name = Path.GetFileName(raw.Trim().Trim('"'));
        if (name.EndsWith(".exe", StringComparison.OrdinalIgnoreCase))
        {
            name = name.Substring(0, name.Length - 4);
        }

        return name.Length == 0 ? fallback : name;
    }

    private (string Log, string LogsDirectory, bool Default) ResolveCheckLoadedLog(string? runningGamePath)
    {
        if (!string.IsNullOrEmpty(Options.Log))
        {
            return (ResolveTierCPath(Options.Log), "", false);
        }

        string? gamePath = TierCLogPaths.GameDirectory(Options.Game) is not null ? Options.Game : runningGamePath;
        string userDir = TierCLogPaths.ResolveUserDirectory(gamePath);
        IReadOnlyList<string> dirs = TierCLogPaths.CandidateLogDirectories(
            userDir,
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData));
        string logsDir = dirs.Count > 0 ? dirs[0] : "";
        string newest = TierCLogPaths.NewestCoreLog(dirs);
        return (newest, logsDir, true);
    }

    public void CheckLoadedVerb()
    {
        string gameName = ProcessNameFromGame(Options.Game, "CK2game");
        (string log, string logsDir, bool defaultLog) = ResolveCheckLoadedLog(null);
        if (DryRun)
        {
            string shown = log.Length > 0 ? log : Path.Combine(logsDir, "CK2SE-*.log");
            WriteLine($"[build] dry-run check-loaded: process {gameName}, log {shown}");
            return;
        }

        WriteLine("=== process ===");
        string? runningGamePath = null;
        Process[] procs = Process.GetProcessesByName(gameName);
        if (procs.Length == 0)
        {
            WriteLine($"  {gameName} is NOT running");
        }
        else
        {
            foreach (Process p in procs)
            {
                string started = "";
                try
                {
                    started = p.StartTime.ToString("HH:mm:ss", CultureInfo.InvariantCulture);
                }
                catch (Exception)
                {
                    started = "--:--:--";
                }

                WriteLine(string.Format(
                    CultureInfo.InvariantCulture,
                    "  {0} pid {1}  started {2}  {3} MB",
                    p.ProcessName,
                    p.Id,
                    started,
                    (p.WorkingSet64 / 1048576.0).ToString("N0", CultureInfo.InvariantCulture)));
            }
        }

        WriteLine("");
        WriteLine("=== loaded CK2SE modules ===");
        int found = 0;
        foreach (Process p in procs)
        {
            ProcessModuleCollection modules;
            try
            {
                modules = p.Modules;
                _ = modules.Count;
            }
            catch (Exception ex)
            {
                WriteLine($"  pid {p.Id}: cannot read modules ({ex.Message})");
                continue;
            }

            if (runningGamePath is null)
            {
                try
                {
                    runningGamePath = p.MainModule?.FileName;
                }
                catch (Exception)
                {
                }
            }

            var interesting = new List<ProcessModule>();
            foreach (ProcessModule module in modules)
            {
                if (System.Text.RegularExpressions.Regex.IsMatch(
                        module.ModuleName,
                        "^(CK2SE|wasd_pan|CK2NET)\\.dll$",
                        System.Text.RegularExpressions.RegexOptions.IgnoreCase))
                {
                    interesting.Add(module);
                }
            }

            if (interesting.Count == 0)
            {
                WriteLine($"  pid {p.Id}: ck2se.dll NOT loaded - {modules.Count} modules, none of ours");
                continue;
            }

            foreach (ProcessModule m in interesting)
            {
                found += 1;
                WriteLine(string.Format(
                    CultureInfo.InvariantCulture,
                    "  pid {0}: {1,-14} at 0x{2:X}  {3} bytes",
                    p.Id,
                    m.ModuleName,
                    m.BaseAddress.ToInt64(),
                    m.ModuleMemorySize.ToString("N0", CultureInfo.InvariantCulture)));
            }
        }

        if (found == 0 && procs.Length > 0)
        {
            WriteLine("");
            WriteLine("  If you started the game from Steam, this is expected: nothing injects.");
            WriteLine("  Start it with:  .\\dist\\CK2SE.exe --wait");
        }

        if (defaultLog && !string.IsNullOrEmpty(runningGamePath))
        {
            (log, logsDir, _) = ResolveCheckLoadedLog(runningGamePath);
        }

        WriteLine("");
        if (defaultLog && log.Length == 0)
        {
            WriteLine($"=== log: {Path.Combine(logsDir, "CK2SE-*.log")} ===");
            WriteLine($"  no dated core log under {logsDir} - the core never ran in this directory");
            foreach (Process p in procs)
            {
                p.Dispose();
            }

            return;
        }

        WriteLine($"=== log: {log} ===");
        if (!File.Exists(log))
        {
            WriteLine("  no log file - the core never ran in this directory");
            foreach (Process p in procs)
            {
                p.Dispose();
            }

            return;
        }

        // The running core holds the log open, so it has to be read with shared access.
        string logText = ReadTextShared(log);
        string normalizedLog = logText.Replace("\r\n", "\n");
        string[] lines = normalizedLog.Length == 0
            ? Array.Empty<string>()
            : normalizedLog.TrimEnd('\n').Split('\n');
        WriteLine($"  {lines.Length} lines, modified {File.GetLastWriteTime(log).ToString("HH:mm:ss", CultureInfo.InvariantCulture)}");
        WriteLine("");
        int start = Math.Max(0, lines.Length - 25);
        for (int i = start; i < lines.Length; i++)
        {
            WriteLine($"  {lines[i]}");
        }

        foreach (Process p in procs)
        {
            p.Dispose();
        }
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr OpenProcess(int access, bool inherit, int pid);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool ReadProcessMemory(IntPtr handle, IntPtr address, byte[] buffer, IntPtr size, out IntPtr read);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool CloseHandle(IntPtr handle);

    public int WasdReadTableVerb()
    {
        string gameName = ProcessNameFromGame(Options.Game, "CK2game");
        long tableRva = TierCRules.ParseRva(Options.TableRva, TierCRules.DefaultTableRva, "--table-rva");
        long flagRva = TierCRules.ParseRva(Options.FlagRva, TierCRules.DefaultFlagRva, "--flag-rva");
        if (DryRun)
        {
            WriteLine($"[build] dry-run wasd-read-table: process {gameName}, table rva 0x{tableRva:X}, flag rva 0x{flagRva:X}");
            return 0;
        }

        Process[] procs = Process.GetProcessesByName(gameName);
        if (procs.Length == 0)
        {
            WriteLine($"{gameName} is not running - start it from the repository root with build\\bin\\Release\\CK2SE.exe --wait");
            return 2;
        }

        const int PROCESS_VM_READ = 0x0010;
        const int PROCESS_QUERY_INFORMATION = 0x0400;
        foreach (Process p in procs)
        {
            ProcessModuleCollection modules;
            try
            {
                modules = p.Modules;
                _ = modules.Count;
            }
            catch (Exception ex)
            {
                WriteLine($"pid {p.Id}: cannot read modules ({ex.Message})");
                continue;
            }

            bool hasCore = false;
            foreach (ProcessModule module in modules)
            {
                if (string.Equals(module.ModuleName, "ck2se.dll", StringComparison.OrdinalIgnoreCase))
                {
                    hasCore = true;
                    break;
                }
            }

            if (!hasCore)
            {
                WriteLine($"pid {p.Id}: ck2se.dll is not loaded in this process");
                continue;
            }

            // The game image base, not the core's: the table lives in CK2game.exe's .data.
            long gameBase = modules[0].BaseAddress.ToInt64();
            string moduleName = modules[0].ModuleName;
            WriteLine($"pid {p.Id}: first module {moduleName} at 0x{gameBase:X}");
            if (!string.Equals(moduleName, "CK2game.exe", StringComparison.OrdinalIgnoreCase))
            {
                WriteLine("  (expected CK2game.exe first in the list; reading anyway)");
            }

            IntPtr handle = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, false, p.Id);
            if (handle == IntPtr.Zero)
            {
                WriteLine($"  cannot open the process (win32 {Marshal.GetLastWin32Error()})");
                continue;
            }

            try
            {
                IntPtr tableAddress = new IntPtr(gameBase + tableRva);
                byte[] buffer = new byte[1024];
                if (!ReadProcessMemory(handle, tableAddress, buffer, new IntPtr(1024), out _))
                {
                    WriteLine($"  read of the table failed (win32 {Marshal.GetLastWin32Error()})");
                    continue;
                }

                uint[] table = new uint[256];
                Buffer.BlockCopy(buffer, 0, table, 0, 1024);

                byte[] flagBuffer = new byte[1];
                bool flagOk = ReadProcessMemory(handle, new IntPtr(gameBase + flagRva), flagBuffer, new IntPtr(1), out _);
                int nonZero = table.Count(v => v != 0);

                WriteLine($"  table at 0x{tableAddress.ToInt64():X}  ({nonZero} non-zero entries)");
                if (flagOk)
                {
                    WriteLine($"  initialised flag = {flagBuffer[0]}");
                }
                else
                {
                    WriteLine("  initialised flag = unreadable");
                }

                WriteLine("");
                WriteLine($"  left  [80] = {table[80]}");
                WriteLine($"  right [79] = {table[79]}");
                WriteLine($"  up    [82] = {table[82]}");
                WriteLine($"  down  [81] = {table[81]}");
                WriteLine("");

                bool patched = table[80] == 4 && table[79] == 7 && table[82] == 26 && table[81] == 22;
                bool vanilla = table[80] == 80 && table[79] == 79 && table[82] == 82 && table[81] == 81;
                WriteLine("  WasdPan v3 pans by events (SDL_GetKeyboardState + SDL_PushEvent) and does not patch this table.");
                if (patched)
                {
                    WriteLine("  VERDICT: the table holds the A/D/W/S scancodes - an input-table patch is in place (not WasdPan v3)");
                }
                else if (vanilla)
                {
                    WriteLine("  VERDICT: vanilla arrow scancodes - expected for WasdPan v3, which leaves this table unchanged");
                }
                else
                {
                    WriteLine("  VERDICT: something else - the table matches neither shape");
                }
            }
            finally
            {
                CloseHandle(handle);
            }
        }

        return 0;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Rect
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct BitmapInfoHeader
    {
        public uint Size;
        public int Width;
        public int Height;
        public ushort Planes;
        public ushort BitCount;
        public uint Compression;
        public uint SizeImage;
        public int XPelsPerMeter;
        public int YPelsPerMeter;
        public uint ClrUsed;
        public uint ClrImportant;
    }

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);

    [DllImport("user32.dll")]
    private static extern bool ShowWindow(IntPtr hWnd, int cmd);

    [DllImport("user32.dll")]
    private static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool GetWindowRect(IntPtr hWnd, out Rect rect);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool PrintWindow(IntPtr hWnd, IntPtr hdc, uint flags);

    [DllImport("user32.dll")]
    private static extern int GetSystemMetrics(int index);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern IntPtr GetDC(IntPtr hWnd);

    [DllImport("user32.dll")]
    private static extern int ReleaseDC(IntPtr hWnd, IntPtr hDC);

    [DllImport("gdi32.dll", SetLastError = true)]
    private static extern IntPtr CreateCompatibleDC(IntPtr hdc);

    [DllImport("gdi32.dll", SetLastError = true)]
    private static extern IntPtr CreateCompatibleBitmap(IntPtr hdc, int width, int height);

    [DllImport("gdi32.dll")]
    private static extern IntPtr SelectObject(IntPtr hdc, IntPtr obj);

    [DllImport("gdi32.dll")]
    private static extern bool DeleteObject(IntPtr obj);

    [DllImport("gdi32.dll")]
    private static extern bool DeleteDC(IntPtr hdc);

    [DllImport("gdi32.dll", SetLastError = true)]
    private static extern bool BitBlt(IntPtr hdcDest, int x, int y, int width, int height, IntPtr hdcSrc, int srcX, int srcY, uint rop);

    [DllImport("gdi32.dll", SetLastError = true)]
    private static extern int GetDIBits(IntPtr hdc, IntPtr hbm, uint start, uint lines, byte[] bits, ref BitmapInfoHeader info, uint usage);

    private static byte[]? ReadPixels(IntPtr hdc, IntPtr hbm, int width, int height)
    {
        var info = new BitmapInfoHeader
        {
            Size = 40,
            Width = width,
            Height = -height,
            Planes = 1,
            BitCount = 32,
            Compression = 0,
        };
        byte[] pixels = new byte[width * height * 4];
        int lines = GetDIBits(hdc, hbm, 0, (uint)height, pixels, ref info, 0);
        return lines == 0 ? null : pixels;
    }

    private static byte[]? CaptureWindowPixels(IntPtr hwnd, int width, int height)
    {
        return CaptureWithBitmap(width, height, (memDc, _) => PrintWindow(hwnd, memDc, 2));
    }

    private static byte[]? CaptureScreenPixels(int width, int height)
    {
        return CaptureWithBitmap(width, height, (memDc, screenDc) => BitBlt(memDc, 0, 0, width, height, screenDc, 0, 0, 0x00CC0020));
    }

    private static byte[]? CaptureWithBitmap(int width, int height, Func<IntPtr, IntPtr, bool> render)
    {
        IntPtr screenDc = GetDC(IntPtr.Zero);
        if (screenDc == IntPtr.Zero)
        {
            return null;
        }

        IntPtr memDc = CreateCompatibleDC(screenDc);
        IntPtr bmp = CreateCompatibleBitmap(screenDc, width, height);
        try
        {
            if (memDc == IntPtr.Zero || bmp == IntPtr.Zero)
            {
                return null;
            }

            bool rendered;
            IntPtr old = SelectObject(memDc, bmp);
            try
            {
                rendered = render(memDc, screenDc);
            }
            finally
            {
                // GetDIBits refuses a bitmap that is still selected into a DC.
                SelectObject(memDc, old);
            }

            return rendered ? ReadPixels(memDc, bmp, width, height) : null;
        }
        finally
        {
            if (bmp != IntPtr.Zero)
            {
                DeleteObject(bmp);
            }

            if (memDc != IntPtr.Zero)
            {
                DeleteDC(memDc);
            }

            ReleaseDC(IntPtr.Zero, screenDc);
        }
    }

    private static class PngWriter
    {
        private static readonly uint[] CrcTable = BuildCrcTable();

        private static uint[] BuildCrcTable()
        {
            var table = new uint[256];
            for (uint n = 0; n < 256; n++)
            {
                uint c = n;
                for (int k = 0; k < 8; k++)
                {
                    c = (c & 1) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                }

                table[n] = c;
            }

            return table;
        }

        private static uint Crc32(byte[] data, int offset, int count)
        {
            uint crc = 0xFFFFFFFFu;
            for (int i = 0; i < count; i++)
            {
                crc = CrcTable[(crc ^ data[offset + i]) & 0xFF] ^ (crc >> 8);
            }

            return crc ^ 0xFFFFFFFFu;
        }

        private static void WriteBigEndian(Stream stream, uint value)
        {
            stream.WriteByte((byte)(value >> 24));
            stream.WriteByte((byte)(value >> 16));
            stream.WriteByte((byte)(value >> 8));
            stream.WriteByte((byte)value);
        }

        private static void WriteChunk(Stream stream, string type, byte[] data)
        {
            byte[] typeBytes = Encoding.ASCII.GetBytes(type);
            WriteBigEndian(stream, (uint)data.Length);
            stream.Write(typeBytes, 0, typeBytes.Length);
            stream.Write(data, 0, data.Length);
            byte[] body = new byte[typeBytes.Length + data.Length];
            Buffer.BlockCopy(typeBytes, 0, body, 0, typeBytes.Length);
            Buffer.BlockCopy(data, 0, body, typeBytes.Length, data.Length);
            WriteBigEndian(stream, Crc32(body, 0, body.Length));
        }

        public static void Write(string path, int width, int height, byte[] bgra)
        {
            int stride = width * 4;
            byte[] raw = new byte[height * (width * 3 + 1)];
            int offset = 0;
            for (int y = 0; y < height; y++)
            {
                raw[offset++] = 0;
                int source = y * stride;
                for (int x = 0; x < width; x++)
                {
                    int pixel = source + (x * 4);
                    raw[offset++] = bgra[pixel + 2];
                    raw[offset++] = bgra[pixel + 1];
                    raw[offset++] = bgra[pixel];
                }
            }

            byte[] compressed;
            using (var memory = new MemoryStream())
            {
                using (var zlib = new ZLibStream(memory, CompressionLevel.Optimal, leaveOpen: true))
                {
                    zlib.Write(raw, 0, raw.Length);
                }

                compressed = memory.ToArray();
            }

            using var file = new FileStream(path, FileMode.Create, FileAccess.Write);
            file.Write(new byte[] { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A }, 0, 8);
            using var header = new MemoryStream();
            WriteBigEndian(header, (uint)width);
            WriteBigEndian(header, (uint)height);
            header.WriteByte(8);
            header.WriteByte(2);
            header.WriteByte(0);
            header.WriteByte(0);
            header.WriteByte(0);
            WriteChunk(file, "IHDR", header.ToArray());
            WriteChunk(file, "IDAT", compressed);
            WriteChunk(file, "IEND", Array.Empty<byte>());
        }
    }

    private static void PrintFileOrEmpty(string path)
    {
        string text = ReadTextShared(path);
        if (text.Length == 0)
        {
            return;
        }

        string normalized = text.Replace("\r\n", "\n");
        if (normalized.EndsWith("\n", StringComparison.Ordinal))
        {
            normalized = normalized.Substring(0, normalized.Length - 1);
        }

        foreach (string line in normalized.Split('\n'))
        {
            Console.Out.WriteLine(line);
        }
    }

    public int SmokeVerb()
    {
        string game = Options.Game;
        if (string.IsNullOrWhiteSpace(game))
        {
            throw new BuildException(
                "smoke needs a CK2game.exe path: pass '--game <path to CK2game.exe>', set CK2_GAME_EXE, or save it " +
                "with 'ck2se configure --set game.exe=<path>'.");
        }

        string build = PathOf("dist");
        string exe = Path.Combine(build, "CK2SE.exe");
        IReadOnlyList<string> logDirs = TierCLogPaths.CandidateLogDirectories(
            TierCLogPaths.ResolveUserDirectory(game),
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData));
        string logsDisplay = logDirs.Count > 0 ? logDirs[0] : Path.Combine("ck2se", "logs");
        string shot = string.IsNullOrEmpty(Options.Shot)
            ? Path.Combine(build, "smoke.png")
            : ResolveTierCPath(Options.Shot);
        string logTail = string.IsNullOrEmpty(Options.LogTail)
            ? Path.Combine(build, "smoke.logtail.txt")
            : ResolveTierCPath(Options.LogTail);

        if (!File.Exists(exe))
        {
            throw new BuildException($"run ck2se build first; CK2SE.exe not found at {exe}");
        }

        if (DryRun)
        {
            WriteLine($"[build] dry-run smoke: launcher {exe} --wait --game {game}");
            WriteLine($"[build] dry-run smoke: wait {Options.MenuWaitSeconds}s, capture {shot} (shot mode {Options.ShotMode}), post WM_CLOSE{(Options.NoClose ? " (no-close set: skipped)" : "")}");
            WriteLine($"[build] dry-run smoke: log tail {logTail} from the newest CK2SE-*.log under {logsDisplay}; nothing was launched");
            return 0;
        }

        var existingLogs = new HashSet<string>(
            TierCLogPaths.ListCoreLogs(logDirs),
            StringComparer.OrdinalIgnoreCase);

        string stdoutPath = Path.Combine(build, "launcher.out.txt");
        string stderrPath = Path.Combine(build, "launcher.err.txt");
        if (File.Exists(stdoutPath))
        {
            File.Delete(stdoutPath);
        }

        if (File.Exists(stderrPath))
        {
            File.Delete(stderrPath);
        }

        WriteLine($"launcher: {exe} --wait --game {game}");
        using var stdoutWriter = new StreamWriter(
            new FileStream(stdoutPath, FileMode.Create, FileAccess.Write, FileShare.ReadWrite),
            new UTF8Encoding(false))
        {
            AutoFlush = true,
        };
        using var stderrWriter = new StreamWriter(
            new FileStream(stderrPath, FileMode.Create, FileAccess.Write, FileShare.ReadWrite),
            new UTF8Encoding(false))
        {
            AutoFlush = true,
        };

        object gate = new object();
        var startInfo = new ProcessStartInfo
        {
            FileName = exe,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
        };
        startInfo.ArgumentList.Add("--wait");
        startInfo.ArgumentList.Add("--game");
        startInfo.ArgumentList.Add(game);
        var launcher = new Process { StartInfo = startInfo };
        launcher.OutputDataReceived += (_, e) =>
        {
            if (e.Data is null)
            {
                return;
            }

            lock (gate)
            {
                stdoutWriter.WriteLine(e.Data);
            }
        };
        launcher.ErrorDataReceived += (_, e) =>
        {
            if (e.Data is null)
            {
                return;
            }

            lock (gate)
            {
                stderrWriter.WriteLine(e.Data);
            }
        };

        Process? gameProcess = null;
        try
        {
            launcher.Start();
            launcher.BeginOutputReadLine();
            launcher.BeginErrorReadLine();

            DateTime deadline = DateTime.UtcNow.AddSeconds(20);
            while (DateTime.UtcNow < deadline)
            {
                Process[] procs = Process.GetProcessesByName("CK2game");
                if (procs.Length > 0)
                {
                    gameProcess = procs[0];
                    for (int i = 1; i < procs.Length; i++)
                    {
                        procs[i].Dispose();
                    }

                    break;
                }

                Thread.Sleep(250);
            }

            if (gameProcess is null)
            {
                WriteLine("FAIL: CK2game.exe did not appear");
                if (!launcher.HasExited)
                {
                    launcher.WaitForExit(5000);
                }

                WriteLine("--- launcher stdout ---");
                PrintFileOrEmpty(stdoutPath);
                WriteLine("--- launcher stderr ---");
                PrintFileOrEmpty(stderrPath);
                return 1;
            }

            WriteLine($"game: pid {gameProcess.Id} started");
            Thread.Sleep(TimeSpan.FromSeconds(Options.MenuWaitSeconds));

            bool alive = false;
            bool responding = false;
            string title = "";
            try
            {
                gameProcess.Refresh();
                alive = !gameProcess.HasExited;
                if (alive)
                {
                    responding = gameProcess.Responding;
                    title = gameProcess.MainWindowTitle ?? "";
                }
            }
            catch (Exception)
            {
                alive = false;
            }

            WriteLine($"after {Options.MenuWaitSeconds}s: alive={alive} responding={responding} title='{title}'");

            try
            {
                string shotMode = Options.ShotMode;
                IntPtr handle = IntPtr.Zero;
                try
                {
                    gameProcess.Refresh();
                    handle = gameProcess.MainWindowHandle;
                }
                catch (Exception)
                {
                    handle = IntPtr.Zero;
                }

                if (handle != IntPtr.Zero)
                {
                    ShowWindow(handle, 9);
                }

                bool shotWritten = false;
                if (handle != IntPtr.Zero && GetWindowRect(handle, out Rect rect))
                {
                    int width = rect.Right - rect.Left;
                    int height = rect.Bottom - rect.Top;
                    if (width > 0 && height > 0)
                    {
                        // PrintWindow reads the window's own content, so it works when the
                        // game is behind the browser or the session has no visible desktop.
                        byte[]? pixels = CaptureWindowPixels(handle, width, height);
                        if (pixels is not null)
                        {
                            if (shotMode == "screen")
                            {
                                string windowShot = Path.Combine(
                                    Path.GetDirectoryName(shot) ?? "",
                                    Path.GetFileNameWithoutExtension(shot) + "-window.png");
                                PngWriter.Write(windowShot, width, height, pixels);
                                WriteLine($"window shot: {windowShot} ({width} x {height})");
                            }
                            else
                            {
                                PngWriter.Write(shot, width, height, pixels);
                                WriteLine($"shot: {shot} ({width} x {height}, window PrintWindow)");
                                shotWritten = true;
                            }
                        }
                        else
                        {
                            WriteLine($"window capture failed: PrintWindow returned no pixels ({width} x {height})");
                        }
                    }
                    else
                    {
                        WriteLine($"window capture skipped: main window is {width} x {height}");
                    }
                }
                else if (shotMode != "screen")
                {
                    WriteLine("window capture skipped: no main window handle");
                }

                if (!shotWritten && shotMode != "window")
                {
                    // The game is usually behind the browser when launched from a script,
                    // and a screen capture would grab whatever is on top.
                    if (handle != IntPtr.Zero)
                    {
                        SetForegroundWindow(handle);
                        Thread.Sleep(1500);
                    }

                    int screenWidth = GetSystemMetrics(0);
                    int screenHeight = GetSystemMetrics(1);
                    if (screenWidth > 0 && screenHeight > 0)
                    {
                        byte[]? screenPixels = CaptureScreenPixels(screenWidth, screenHeight);
                        if (screenPixels is not null)
                        {
                            PngWriter.Write(shot, screenWidth, screenHeight, screenPixels);
                            string kind = shotMode == "screen" ? "screen" : "screen fallback";
                            WriteLine($"shot: {shot} ({screenWidth} x {screenHeight}, {kind})");
                            shotWritten = true;
                        }
                        else
                        {
                            WriteLine("screen capture failed: BitBlt returned no pixels");
                        }
                    }
                    else
                    {
                        WriteLine("screen capture skipped: no screen metrics");
                    }
                }

                if (!shotWritten)
                {
                    WriteLine($"WARN: shot mode '{shotMode}' wrote no capture for {shot}");
                }
            }
            catch (Exception ex)
            {
                WriteLine($"screenshot failed: {ex.Message}");
            }

            if (!Options.NoClose)
            {
                IntPtr handle = IntPtr.Zero;
                try
                {
                    gameProcess.Refresh();
                    handle = gameProcess.MainWindowHandle;
                }
                catch (Exception)
                {
                    handle = IntPtr.Zero;
                }

                if (handle != IntPtr.Zero)
                {
                    PostMessage(handle, 0x0010, IntPtr.Zero, IntPtr.Zero);
                    WriteLine("posted WM_CLOSE");
                }
                else
                {
                    WriteLine("WARN: no main window handle, cannot post WM_CLOSE");
                }

                if (!gameProcess.WaitForExit(30000))
                {
                    WriteLine("WARN: game still running 30s after WM_CLOSE");
                }
                else
                {
                    int exitCode = 0;
                    try
                    {
                        exitCode = gameProcess.ExitCode;
                    }
                    catch (Exception)
                    {
                    }

                    WriteLine($"game exited, exit code {exitCode}");
                }

                if (!launcher.WaitForExit(10000))
                {
                    WriteLine("WARN: launcher still running");
                }
                else
                {
                    WriteLine($"launcher exit code {launcher.ExitCode}");
                }
            }
        }
        finally
        {
            lock (gate)
            {
                stdoutWriter.Flush();
                stderrWriter.Flush();
            }

            launcher.Dispose();
            gameProcess?.Dispose();
        }

        string log = TierCLogPaths.NewestCoreLog(logDirs, existingLogs);
        if (log.Length > 0)
        {
            WriteLine($"--- core log: {log} ---");
            string logText = ReadTextShared(log);
            string normalized = logText.Replace("\r\n", "\n");
            if (normalized.EndsWith("\n", StringComparison.Ordinal))
            {
                normalized = normalized.Substring(0, normalized.Length - 1);
            }

            if (normalized.Length > 0)
            {
                foreach (string line in normalized.Split('\n'))
                {
                    WriteLine(line);
                }
            }

            File.WriteAllText(logTail, logText, new UTF8Encoding(false));
        }
        else
        {
            WriteLine("--- core log ---");
            WriteLine($"(no new CK2SE-*.log under {(logDirs.Count > 0 ? string.Join(", ", logDirs) : "ck2se\\logs")})");
        }

        WriteLine("--- launcher stdout ---");
        PrintFileOrEmpty(stdoutPath);
        WriteLine("--- launcher stderr ---");
        PrintFileOrEmpty(stderrPath);
        return 0;
    }
}

// Resolves the dated core log under <CK2 user dir>\ck2se\logs (with the
// %LOCALAPPDATA%\ck2se\logs fallback) the same way the launcher and core do.
public static class TierCLogPaths
{
    public const string CorePrefix = "CK2SE-";
    public const string RefusedPrefix = "CK2SE-refused-";

    public static string LogDirectoryForUserDir(string userDir)
    {
        return Path.Combine(userDir, "ck2se", "logs");
    }

    public static string ParseUserDirFile(string text)
    {
        if (string.IsNullOrEmpty(text))
        {
            return "";
        }

        if (text[0] == '\uFEFF')
        {
            text = text.Substring(1);
        }

        int newline = text.IndexOf('\n');
        string line = newline >= 0 ? text.Substring(0, newline) : text;
        line = line.Trim();
        if (line.Length >= 2 && line[0] == '"' && line[line.Length - 1] == '"')
        {
            line = line.Substring(1, line.Length - 2).Trim();
        }

        return line;
    }

    public static string? GameDirectory(string? gameOption)
    {
        if (string.IsNullOrWhiteSpace(gameOption))
        {
            return null;
        }

        string expanded = ConfigPaths.Expand(gameOption);
        if (!Path.IsPathFullyQualified(expanded) &&
            expanded.IndexOfAny(new[] { '\\', '/' }) < 0 &&
            !File.Exists(expanded))
        {
            return null;
        }

        string full;
        try
        {
            full = Path.GetFullPath(expanded);
        }
        catch (Exception)
        {
            return null;
        }

        return Path.GetDirectoryName(full);
    }

    public static string ResolveUserDirectory(string? gameOption, string? documentsDirectory = null,
        Func<string, string?>? readText = null)
    {
        string? gameDir = GameDirectory(gameOption);
        if (gameDir is not null)
        {
            string userDirFile = Path.Combine(gameDir, "userdir.txt");
            string? text = null;
            if (readText is not null)
            {
                text = readText(userDirFile);
            }
            else if (File.Exists(userDirFile))
            {
                try
                {
                    text = File.ReadAllText(userDirFile, Encoding.UTF8);
                }
                catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
                {
                }
            }

            string parsed = text is null ? "" : ParseUserDirFile(text);
            if (parsed.Length > 0)
            {
                return Path.IsPathFullyQualified(parsed)
                    ? Path.GetFullPath(parsed)
                    : Path.GetFullPath(Path.Combine(gameDir, parsed));
            }
        }

        string? docs = documentsDirectory;
        if (string.IsNullOrWhiteSpace(docs))
        {
            try
            {
                docs = Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments);
            }
            catch (Exception)
            {
                docs = null;
            }
        }

        if (!string.IsNullOrWhiteSpace(docs))
        {
            return Path.Combine(docs, "Paradox Interactive", "Crusader Kings II");
        }

        return "";
    }

    public static IReadOnlyList<string> CandidateLogDirectories(string? userDir, string? localAppData)
    {
        var dirs = new List<string>();
        void Add(string? baseDir)
        {
            if (string.IsNullOrWhiteSpace(baseDir))
            {
                return;
            }

            string full = LogDirectoryForUserDir(baseDir);
            if (dirs.Any(existing => string.Equals(existing, full, StringComparison.OrdinalIgnoreCase)))
            {
                return;
            }

            dirs.Add(full);
        }

        Add(userDir);
        Add(localAppData);
        return dirs;
    }

    public static bool IsCoreLogName(string name)
    {
        return name.StartsWith(CorePrefix, StringComparison.OrdinalIgnoreCase) &&
               !name.StartsWith(RefusedPrefix, StringComparison.OrdinalIgnoreCase) &&
               name.EndsWith(".log", StringComparison.OrdinalIgnoreCase);
    }

    public static IReadOnlyList<string> ListCoreLogs(IEnumerable<string> directories)
    {
        var logs = new List<string>();
        foreach (string dir in directories)
        {
            if (string.IsNullOrWhiteSpace(dir) || !Directory.Exists(dir))
            {
                continue;
            }

            try
            {
                foreach (string file in Directory.EnumerateFiles(dir))
                {
                    if (IsCoreLogName(Path.GetFileName(file)))
                    {
                        logs.Add(file);
                    }
                }
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
            }
        }

        return logs;
    }

    public static string NewestCoreLog(IEnumerable<string> directories, ISet<string>? exclude = null)
    {
        string best = "";
        DateTime bestTime = DateTime.MinValue;
        bool found = false;
        foreach (string file in ListCoreLogs(directories))
        {
            if (exclude is not null && exclude.Contains(file))
            {
                continue;
            }

            DateTime time;
            try
            {
                time = File.GetLastWriteTimeUtc(file);
            }
            catch (Exception)
            {
                continue;
            }

            if (!found || time >= bestTime)
            {
                best = file;
                bestTime = time;
                found = true;
            }
        }

        return best;
    }
}
