using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using Microsoft.Win32.SafeHandles;

namespace Ck2Net.Surface;

/// <summary>The dumped address space: a virtual address to a file offset, and the bytes at it.</summary>
internal sealed class ImageFile : IDisposable
{
    internal readonly struct Range
    {
        internal Range(long start, long size, long fileAt)
        {
            Start = start;
            Size = size;
            FileAt = fileAt;
        }

        internal long Start { get; }

        internal long Size { get; }

        internal long FileAt { get; }

        internal long End => Start + Size;
    }

    internal readonly struct Module
    {
        internal Module(long baseAddress, long size, string name)
        {
            Base = baseAddress;
            Size = size;
            Name = name;
        }

        internal long Base { get; }

        internal long Size { get; }

        internal string Name { get; }
    }

    private readonly SafeFileHandle _handle;
    private readonly Range[] _ranges;
    private readonly Module[] _modules;
    private readonly string _dumpPath;
    private string? _fingerprint;

    private ImageFile(string dumpPath, SafeFileHandle handle, Range[] ranges, Module[] modules)
    {
        _dumpPath = dumpPath;
        _handle = handle;
        _ranges = ranges;
        _modules = modules;
    }

    internal IReadOnlyList<Range> Ranges => _ranges;

    internal IReadOnlyList<Module> Modules => _modules;

    internal string DumpPath => _dumpPath;

    internal long Bytes { get; private init; }

    /// <summary>A cheap identity of the dump's contents: its byte count, every memory range's start, size and file offset, and the first and last mebibyte of the file.</summary>
    internal string Fingerprint()
    {
        if (!string.IsNullOrEmpty(_fingerprint))
            return _fingerprint!;

        using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA256);
        Span<byte> number = stackalloc byte[8];
        BitConverter.TryWriteBytes(number, Bytes);
        hash.AppendData(number);
        BitConverter.TryWriteBytes(number, (long)_ranges.Length);
        hash.AppendData(number);
        foreach (Range range in _ranges)
        {
            BitConverter.TryWriteBytes(number, range.Start);
            hash.AppendData(number);
            BitConverter.TryWriteBytes(number, range.Size);
            hash.AppendData(number);
            BitConverter.TryWriteBytes(number, range.FileAt);
            hash.AppendData(number);
        }

        AppendSample(hash, 0, (int)Math.Min(SampleBytes, Bytes));
        AppendSample(hash, Math.Max(0, Bytes - SampleBytes), (int)Math.Min(SampleBytes, Bytes));

        _fingerprint = Convert.ToHexStringLower(hash.GetHashAndReset());
        return _fingerprint!;
    }

    private const int SampleBytes = 1 << 20;

    private void AppendSample(IncrementalHash hash, long from, int length)
    {
        if (length <= 0)
            return;
        byte[] buffer = new byte[length];
        int read = 0;
        while (read < length)
        {
            int got = RandomAccess.Read(_handle, buffer.AsSpan(read), from + read);
            if (got <= 0)
                break;
            read += got;
        }
        hash.AppendData(buffer, 0, read);
    }

    private const uint MinidumpSignature = 0x504d444d;

    private const uint StreamModuleList = 4;

    private const uint StreamMemory64List = 9;

    private const int HeaderBytes = 32;

    private const int DirectoryEntryBytes = 12;

    private const int ModuleEntryBytes = 108;

    private const int ModuleNameRva = 20;

    private const int MemoryHeaderBytes = 16;

    private const int MemoryEntryBytes = 16;

    /// <summary>The ranges and modules of a minidump, read with positioned reads of its header, module list and memory list.</summary>
    internal static ImageFile Load(string dumpPath, out long milliseconds)
    {
        string full = Path.GetFullPath(dumpPath);
        if (!File.Exists(full))
            throw new ImageException($"the image is not there: {full}");

        long fileLength = new FileInfo(full).Length;
        SafeFileHandle handle = File.OpenHandle(full, FileMode.Open, FileAccess.Read, FileShare.Read);
        try
        {
            var watch = Stopwatch.StartNew();
            ReadIndex(full, handle, fileLength, out List<Range> ranges, out List<Module> modules);
            milliseconds = watch.ElapsedMilliseconds;

            if (ranges.Count == 0)
                throw new ImageException($"the dump carries no MINIDUMP_MEMORY64_LIST ranges: {full}");

            for (int index = 0; index < ranges.Count; ++index)
            {
                Range range = ranges[index];
                if (range.Size <= 0 || range.FileAt < 0 || range.FileAt + range.Size > fileLength)
                {
                    throw new ImageException(
                        $"dumped range {index} (0x{range.Start:x}, {range.Size} bytes) maps to file offset {range.FileAt}, " +
                        $"outside the {fileLength} bytes of {full}");
                }
            }

            ranges.Sort((left, right) => left.Start.CompareTo(right.Start));
            for (int index = 1; index < ranges.Count; ++index)
            {
                if (ranges[index].Start < ranges[index - 1].End)
                    throw new ImageException(
                        $"two dumped ranges overlap at 0x{ranges[index].Start:x}: the index is not this dump");
            }

            return new ImageFile(full, handle, ranges.ToArray(), modules.ToArray()) { Bytes = fileLength };
        }
        catch
        {
            handle.Dispose();
            throw;
        }
    }

    /// <summary>The minidump header, stream directory, module list and MEMORY64_LIST as ranges: the memory list's data must start where its descriptor table ends.</summary>
    private static void ReadIndex(string path, SafeFileHandle handle, long fileLength,
        out List<Range> ranges, out List<Module> modules)
    {
        ranges = new List<Range>();
        modules = new List<Module>();

        byte[] head = ReadExact(handle, 0, HeaderBytes, path);
        if (BinaryPrimitives.ReadUInt32LittleEndian(head) != MinidumpSignature)
            throw new ImageException($"{path} is not a minidump (no MDMP signature)");

        uint streamCount = BinaryPrimitives.ReadUInt32LittleEndian(head.AsSpan(8));
        uint directoryRva = BinaryPrimitives.ReadUInt32LittleEndian(head.AsSpan(12));
        long directoryBytes = (long)streamCount * DirectoryEntryBytes;
        if (directoryBytes > int.MaxValue || directoryRva + directoryBytes > fileLength)
        {
            throw new ImageException(
                $"the minidump directory ({streamCount} stream(s) at 0x{directoryRva:x}) runs past the {fileLength} bytes of {path}");
        }

        byte[] directory = ReadExact(handle, directoryRva, (int)directoryBytes, path);
        uint moduleRva = 0, memoryRva = 0;
        for (int index = 0; index < streamCount; ++index)
        {
            ReadOnlySpan<byte> entry = directory.AsSpan(index * DirectoryEntryBytes, DirectoryEntryBytes);
            uint type = BinaryPrimitives.ReadUInt32LittleEndian(entry);
            uint rva = BinaryPrimitives.ReadUInt32LittleEndian(entry[8..]);
            if (type == StreamModuleList)
                moduleRva = rva;
            else if (type == StreamMemory64List)
                memoryRva = rva;
        }

        if (moduleRva != 0)
            ReadModules(handle, fileLength, path, moduleRva, modules);
        if (memoryRva != 0)
            ReadMemoryRanges(handle, fileLength, path, memoryRva, ranges);
    }

    private static void ReadModules(SafeFileHandle handle, long fileLength, string path, uint streamRva, List<Module> modules)
    {
        byte[] countBytes = ReadExact(handle, streamRva, 4, path);
        uint count = BinaryPrimitives.ReadUInt32LittleEndian(countBytes);
        long tableBytes = (long)count * ModuleEntryBytes;
        if (tableBytes > int.MaxValue || streamRva + 4L + tableBytes > fileLength)
        {
            throw new ImageException(
                $"the minidump module list ({count} module(s) at 0x{streamRva:x}) runs past the {fileLength} bytes of {path}");
        }

        byte[] table = ReadExact(handle, streamRva + 4L, (int)tableBytes, path);
        for (int index = 0; index < count; ++index)
        {
            ReadOnlySpan<byte> entry = table.AsSpan(index * ModuleEntryBytes, ModuleEntryBytes);
            ulong baseAddress = BinaryPrimitives.ReadUInt64LittleEndian(entry);
            uint size = BinaryPrimitives.ReadUInt32LittleEndian(entry[8..]);
            uint nameRva = BinaryPrimitives.ReadUInt32LittleEndian(entry[ModuleNameRva..]);
            if (baseAddress > long.MaxValue)
                throw new ImageException($"module {index} has a base address an index cannot carry: 0x{baseAddress:x}");

            byte[] lengthBytes = ReadExact(handle, nameRva, 4, path);
            uint nameLength = BinaryPrimitives.ReadUInt32LittleEndian(lengthBytes);
            if (nameLength > int.MaxValue || nameRva + 4L + nameLength > fileLength)
            {
                throw new ImageException(
                    $"module {index}'s name ({nameLength} bytes at 0x{nameRva:x}) runs past the {fileLength} bytes of {path}");
            }

            string name = Encoding.Unicode.GetString(ReadExact(handle, nameRva + 4L, (int)nameLength, path));
            int nul = name.IndexOf('\0');
            if (nul >= 0)
                name = name[..nul];
            modules.Add(new Module((long)baseAddress, size, name));
        }
    }

    private static void ReadMemoryRanges(SafeFileHandle handle, long fileLength, string path, uint streamRva, List<Range> ranges)
    {
        byte[] head = ReadExact(handle, streamRva, MemoryHeaderBytes, path);
        ulong countRaw = BinaryPrimitives.ReadUInt64LittleEndian(head);
        ulong dataRvaRaw = BinaryPrimitives.ReadUInt64LittleEndian(head.AsSpan(8));
        if (countRaw > long.MaxValue || dataRvaRaw > long.MaxValue)
            throw new ImageException("the memory list carries a descriptor count or data offset too large for this index");

        long count = (long)countRaw;
        long dataRva = (long)dataRvaRaw;
        long tableBytes;
        long tableEnd;
        try
        {
            tableBytes = checked(count * MemoryEntryBytes);
            tableEnd = checked((long)streamRva + MemoryHeaderBytes + tableBytes);
        }
        catch (OverflowException)
        {
            throw new ImageException($"the memory list carries {count} descriptor(s), too many for this index");
        }

        if (dataRva != tableEnd)
        {
            throw new ImageException(
                $"the memory list's data starts at file offset {dataRva}, but its {count} descriptors end at {tableEnd}");
        }
        if (tableBytes > int.MaxValue || tableEnd > fileLength)
            throw new ImageException($"the memory list's {count} descriptor(s) run past the {fileLength} bytes of {path}");

        byte[] table = ReadExact(handle, (long)streamRva + MemoryHeaderBytes, (int)tableBytes, path);
        long cursor = dataRva;
        for (long index = 0; index < count; ++index)
        {
            ReadOnlySpan<byte> entry = table.AsSpan((int)(index * MemoryEntryBytes), MemoryEntryBytes);
            ulong startRaw = BinaryPrimitives.ReadUInt64LittleEndian(entry);
            ulong sizeRaw = BinaryPrimitives.ReadUInt64LittleEndian(entry[8..]);
            if (startRaw > long.MaxValue || sizeRaw == 0 || sizeRaw > long.MaxValue)
            {
                throw new ImageException(
                    $"memory range {index} at 0x{startRaw:x} has a size an index cannot carry: {sizeRaw}");
            }

            long start = (long)startRaw;
            long size = (long)sizeRaw;
            if (cursor < tableEnd || cursor > fileLength || size > fileLength - cursor)
            {
                throw new ImageException(
                    $"memory range {index} at virtual 0x{start:x} ({size} bytes) would sit at file offset " +
                    $"{cursor}, outside the {fileLength} bytes of {path}");
            }

            ranges.Add(new Range(start, size, cursor));
            cursor += size;
        }
    }

    private static byte[] ReadExact(SafeFileHandle handle, long offset, int length, string path)
    {
        byte[] buffer = new byte[length];
        int read = 0;
        while (read < length)
        {
            int got = RandomAccess.Read(handle, buffer.AsSpan(read), offset + read);
            if (got <= 0)
                throw new ImageException($"short read at file offset {offset + read}: {read} of {length} bytes of {path}");
            read += got;
        }
        return buffer;
    }

    /// <summary>The range holding [address, address + length), or false and the reason it is not one range: absent from the image, or ending past the range that holds its first byte.</summary>
    internal bool TryMap(long address, int length, out Range range, out long fileAt, out string refusal)
    {
        range = default;
        fileAt = 0;
        refusal = string.Empty;
        if (length <= 0)
        {
            refusal = $"a {length}-byte read at 0x{address:x} is not a read";
            return false;
        }

        int low = 0;
        int high = _ranges.Length - 1;
        int found = -1;
        while (low <= high)
        {
            int middle = (low + high) / 2;
            if (_ranges[middle].Start <= address)
            {
                found = middle;
                low = middle + 1;
            }
            else
            {
                high = middle - 1;
            }
        }

        if (found < 0 || address >= _ranges[found].End)
        {
            refusal = $"0x{address:x} + {length} is not in the image ({_ranges.Length} dumped ranges)";
            return false;
        }

        Range holder = _ranges[found];
        if (address + length > holder.End)
        {
            refusal =
                $"a {length}-byte read at 0x{address:x} runs past the end of the dumped range " +
                $"0x{holder.Start:x}-0x{holder.End:x}";
            return false;
        }

        range = holder;
        fileAt = holder.FileAt + (address - holder.Start);
        return true;
    }

    /// <summary>Is [address, address + length) inside one dumped range.</summary>
    internal bool Contains(long address, int length) => TryMap(address, length, out _, out _, out _);

    /// <summary>The bytes of [address, address + length).</summary>
    internal bool TryRead(long address, int length, out byte[]? bytes, out string refusal)
    {
        bytes = null;
        if (!TryMap(address, length, out _, out long fileAt, out refusal))
            return false;

        var buffer = new byte[length];
        int read = 0;
        while (read < length)
        {
            int got = RandomAccess.Read(_handle, buffer.AsSpan(read), fileAt + read);
            if (got <= 0)
            {
                refusal = $"the image ends at file offset {fileAt + read} while reading 0x{address:x}";
                return false;
            }
            read += got;
        }

        bytes = buffer;
        return true;
    }

    internal bool TryReadS64(long address, out long value, out string refusal)
    {
        value = 0;
        if (!TryRead(address, 8, out byte[]? bytes, out refusal))
            return false;
        value = BitConverter.ToInt64(bytes!, 0);
        return true;
    }

    internal bool TryReadU64(long address, out ulong value, out string refusal)
    {
        value = 0;
        if (!TryRead(address, 8, out byte[]? bytes, out refusal))
            return false;
        value = BitConverter.ToUInt64(bytes!, 0);
        return true;
    }

    internal bool TryReadI32(long address, out int value, out string refusal)
    {
        value = 0;
        if (!TryRead(address, 4, out byte[]? bytes, out refusal))
            return false;
        value = BitConverter.ToInt32(bytes!, 0);
        return true;
    }

    internal bool TryReadU32(long address, out uint value, out string refusal)
    {
        value = 0;
        if (!TryRead(address, 4, out byte[]? bytes, out refusal))
            return false;
        value = BitConverter.ToUInt32(bytes!, 0);
        return true;
    }

    public void Dispose() => _handle.Dispose();
}

/// <summary>A refusal by name: the image, the manifest or the reader said why.</summary>
internal sealed class ImageException : Exception
{
    internal ImageException(string message)
        : base(message)
    {
    }
}

/// <summary>Where the image reader looks: the repo root, and the image directory to read.</summary>
internal static class ImagePaths
{
    /// <summary>The committed census fixture's folder: its save name and hash are placeholders, and the world fingerprint ties it to a capture.</summary>
    internal const string CommittedCorpusDirectory = "ck2net/test/corpus/save-5a17f1c7e000";

    /// <summary>An explicit directory, then CK2NET_IMAGE; empty when no capture is named.</summary>
    internal static string Resolve(string? argument)
    {
        if (!string.IsNullOrEmpty(argument))
            return argument!;
        string? environment = Environment.GetEnvironmentVariable("CK2NET_IMAGE");
        return string.IsNullOrEmpty(environment) ? string.Empty : environment!;
    }

    /// <summary>The per-character save witness is opt-in: CK2NET_SAVE_WITNESS names it; empty when absent.</summary>
    internal static string SaveWitness()
    {
        string? environment = Environment.GetEnvironmentVariable("CK2NET_SAVE_WITNESS");
        return string.IsNullOrEmpty(environment) ? string.Empty : environment!;
    }

    /// <summary>The member manifest the host reads: the repo's table, or the copy CK2NET_MEMBERS names.</summary>
    internal static string MembersManifest
    {
        get
        {
            string? named = Environment.GetEnvironmentVariable("CK2NET_MEMBERS");
            return string.IsNullOrEmpty(named)
                ? Path.Combine(RepoRoot(), "ck2net", "gen", "base", "members.csv")
                : named!;
        }
    }

    internal static string RepoRoot()
    {
        var directory = new DirectoryInfo(AppContext.BaseDirectory);
        while (directory is not null)
        {
            if (File.Exists(Path.Combine(directory.FullName, "ck2net", "gen", "base", "members.csv")))
                return directory.FullName;
            directory = directory.Parent;
        }

        return AppContext.BaseDirectory;
    }
}
