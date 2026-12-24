using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Numerics;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class Ck2AlGenerate
{
    // Ids freeze on first publication: ck2al/gen/ledger.csv holds every published id -> symbol -> address and
    // this generator refuses to move one. New symbols take the next free id in their band, whatever their address.
    // Format 2 records carry an ascending uleb128 id delta, an ascending uleb128 rva delta for functions (the exe
    // is pinned, so their rva ascends), and an absolute little-endian u32 rva for data (a data id's rva may descend).
    // Deterministic by construction: rows sorted by entry, ids from the ledger, stamp from the exe bytes - no
    // timestamps, no locale-dependent formatting, no hash iteration order in the output.

    private const string GameVersionLabel = "3-3-3-0";
    private const string VTablesLabel = "ck2net/gen/census/vtable-classes.csv";
    private const int FormatVersion = 2;
    private const int PointerSize = 8;
    private const long DataIdBase = 200000;
    private const long MaxU32 = 0xffffffffL;
    private const int HeaderSize = 102;
    private static readonly int[] GameVersion = { 3, 3, 3, 0 };
    private static readonly byte[] Magic = { (byte)'C', (byte)'K', (byte)'2', (byte)'A', (byte)'L', 0 };
    private static readonly UTF8Encoding Utf8 = new UTF8Encoding(false);

    private const string NamesHeader =
        "id,address,name,role,owner,keyword,type,params,signature,summary,source,confidence,provenance";
    private static readonly string[] NamesColumns =
    {
        "id", "address", "name", "role", "owner", "keyword", "type", "params", "signature", "summary",
        "source", "confidence", "provenance",
    };
    private static readonly string[] AllowedRoles =
    {
        "field", "effect", "trigger", "command", "dispatch", "engine", "vtable", "global", "code",
    };
    private static readonly string[] SourceTokens =
    {
        "ck2net-member", "ck2net-native", "ck2net-dispatch", "ck2net-vtable", "ck2net-runtime",
        "ck2net-census", "ck2net-docs", "kb-name", "kb-keyword", "kb-claim", "findings", "curated",
        "ck2al-globals",
    };
    private static readonly HashSet<string> AllowedSourceTokens = new(SourceTokens, StringComparer.Ordinal);
    private static readonly string[] KindOrder =
    {
        "function", "thunk", "import_stub", "seh_unwind", "vtable", "global", "code",
    };
    private static readonly string[] RoleOrder =
    {
        "field", "effect", "trigger", "command", "dispatch", "engine", "vtable", "global", "code", "",
    };
    private static readonly Regex NamePattern = new("^[A-Za-z_~][A-Za-z0-9_:.]*$", RegexOptions.Compiled);
    private static readonly Regex KeywordPattern = new("^[A-Za-z_][A-Za-z0-9_]*(?:\\|[A-Za-z_][A-Za-z0-9_]*)*$", RegexOptions.Compiled);
    private static readonly Regex LocatorPattern = new("^0x1[0-9A-F]{8}(?:#L\\d+(?:-L\\d+)?)?$", RegexOptions.Compiled);
    private static readonly Regex SyntheticPrefix = new("^(?:FUN_|DAT_|PTR_|sub_|LAB_|Unwind@)", RegexOptions.Compiled);
    private static readonly Regex BannedText = new(
        "artifact:|\\bout" + "/|docs" + "/findings|ck2-[a-z0-9]|\\bFUN_|\\bDAT_|\\bPTR_|\\bsub_|\\bLAB_|Unwind@|0x1[0-9a-fA-F]{8}|\\bclaim \\d+\\b|smoke test",
        RegexOptions.Compiled | RegexOptions.IgnoreCase);

    private sealed class Failure : Exception
    {
        public Failure(string message) : base(message)
        {
        }
    }

    private sealed class PeSection
    {
        public string Name = "";
        public uint VirtualSize;
        public uint VirtualAddress;
    }

    private sealed class PeInfo
    {
        public byte[] Bytes = Array.Empty<byte>();
        public ushort Machine;
        public ushort SectionCount;
        public uint Timestamp;
        public uint EntryRva;
        public BigInteger ImageBase;
        public uint SizeOfImage;
        public uint Checksum;
        public List<PeSection> Sections = new();
        public byte[] Sha256 = Array.Empty<byte>();
    }

    private sealed class Row
    {
        public BigInteger Entry;
        public BigInteger Rva;
        public string Name = "";
        public long Id;
        public string Source = "";
        public string Kind = "";
        public string Band = "";
        public string Size = "";
        public string Tu = "";
        public string Section = "";
        public string Role = "";
        public string Owner = "";
        public string Keyword = "";
        public string Type = "";
        public string Params = "";
        public string Signature = "";
        public string Summary = "";
        public string Provenance = "";
        public string Confidence = "";
    }

    private sealed class LedgerRow
    {
        public long Id;
        public string Band = "";
        public string Kind = "";
        public string Symbol = "";
        public BigInteger Address;
    }

    private sealed class NameRow
    {
        public long Id;
        public string Address = "";
        public string Name = "";
        public string Role = "";
        public string Owner = "";
        public string Keyword = "";
        public string Type = "";
        public string Params = "";
        public string Signature = "";
        public string Summary = "";
        public string Source = "";
        public string Confidence = "";
        public string Provenance = "";
    }

    private sealed class VtableInfo
    {
        public string ClassName = "";
        public string Label = "";
        public long Slots;
    }

    private sealed class Rename
    {
        public long Id;
        public BigInteger Address;
        public string FromSymbol = "";
        public string ToSymbol = "";
        public string FromKind = "";
        public string ToKind = "";
    }

    private sealed class OutputFile
    {
        public string Path = "";
        public byte[] Data = Array.Empty<byte>();
    }

    [System.Diagnostics.CodeAnalysis.DoesNotReturn]
    private static void Fail(string message)
    {
        throw new Failure(message);
    }

    private static string HexLower(BigInteger value)
    {
        if (value.IsZero)
        {
            return "0";
        }

        var digits = new StringBuilder();
        BigInteger current = value;
        const string alphabet = "0123456789abcdef";
        while (current > 0)
        {
            digits.Insert(0, alphabet[(int)(current & 0xf)]);
            current >>= 4;
        }

        return digits.ToString();
    }

    private static string HexUpper(BigInteger value)
    {
        return HexLower(value).ToUpperInvariant();
    }

    private static string CsvAddress(BigInteger entry)
    {
        return "0x" + HexUpper(entry);
    }

    private static BigInteger ParseHex(string text)
    {
        BigInteger value = BigInteger.Zero;
        for (int i = 2; i < text.Length; i += 1)
        {
            char ch = text[i];
            int digit;
            if (ch >= '0' && ch <= '9')
            {
                digit = ch - '0';
            }
            else if (ch >= 'a' && ch <= 'f')
            {
                digit = ch - 'a' + 10;
            }
            else
            {
                digit = ch - 'A' + 10;
            }

            value = value * 16 + digit;
        }

        return value;
    }

    private static string JsonCell(string? cell)
    {
        return cell is null ? "undefined" : ToolCommon.JsonQuote(cell);
    }

    private static string? CellAt(List<string> row, int index)
    {
        return index >= 0 && index < row.Count ? row[index] : null;
    }

    private static Dictionary<string, int> ColumnIndex(List<string> header)
    {
        var columns = new Dictionary<string, int>(StringComparer.Ordinal);
        for (int i = 0; i < header.Count; i += 1)
        {
            columns[header[i]] = i;
        }

        return columns;
    }

    private static uint ReadU16(byte[] bytes, long offset)
    {
        if (offset < 0 || offset + 2 > bytes.Length)
        {
            Fail("unexpected end of file while reading the PE header");
        }

        int at = (int)offset;
        return (uint)(bytes[at] | (bytes[at + 1] << 8));
    }

    private static uint ReadU32(byte[] bytes, long offset)
    {
        if (offset < 0 || offset + 4 > bytes.Length)
        {
            Fail("unexpected end of file while reading the PE header");
        }

        int at = (int)offset;
        return (uint)(bytes[at] | (bytes[at + 1] << 8) | (bytes[at + 2] << 16) | (bytes[at + 3] << 24));
    }

    private static BigInteger ReadU64(byte[] bytes, long offset)
    {
        if (offset < 0 || offset + 8 > bytes.Length)
        {
            Fail("unexpected end of file while reading the PE header");
        }

        ulong value = 0;
        for (int i = 0; i < 8; i += 1)
        {
            value |= (ulong)bytes[(int)(offset + i)] << (8 * i);
        }

        return new BigInteger(value);
    }

    private static string Ascii(byte[] bytes, long offset, int length)
    {
        if (offset < 0 || offset + length > bytes.Length)
        {
            Fail("unexpected end of file while reading the PE header");
        }

        var chars = new char[length];
        for (int i = 0; i < length; i += 1)
        {
            chars[i] = (char)bytes[(int)(offset + i)];
        }

        return new string(chars);
    }

    private static void WriteU32(byte[] buffer, int offset, uint value)
    {
        buffer[offset] = (byte)(value & 0xff);
        buffer[offset + 1] = (byte)((value >> 8) & 0xff);
        buffer[offset + 2] = (byte)((value >> 16) & 0xff);
        buffer[offset + 3] = (byte)((value >> 24) & 0xff);
    }

    private static PeInfo ParsePe(string filePath)
    {
        if (!File.Exists(filePath))
        {
            Fail($"game executable not found: {filePath}");
        }

        byte[] bytes = File.ReadAllBytes(filePath);
        if (bytes.Length < 0x40 || Ascii(bytes, 0, 2) != "MZ")
        {
            Fail($"{filePath} is not a PE file (missing MZ)");
        }

        uint peOff = ReadU32(bytes, 0x3c);
        if (Ascii(bytes, peOff, 4) != "PE\0\0")
        {
            Fail($"{filePath} has no PE signature at 0x{peOff.ToString("x", CultureInfo.InvariantCulture)}");
        }

        long coff = peOff + 4L;
        ushort machine = (ushort)ReadU16(bytes, coff);
        ushort sectionCount = (ushort)ReadU16(bytes, coff + 2);
        uint timestamp = ReadU32(bytes, coff + 4);
        ushort optionalSize = (ushort)ReadU16(bytes, coff + 16);
        long optional = coff + 20;
        ushort magic = (ushort)ReadU16(bytes, optional);
        if (magic != 0x20b)
        {
            Fail($"{filePath} is not PE32+ (optional magic 0x{magic.ToString("x", CultureInfo.InvariantCulture)})");
        }

        uint entryRva = ReadU32(bytes, optional + 16);
        BigInteger imageBase = ReadU64(bytes, optional + 24);
        uint sizeOfImage = ReadU32(bytes, optional + 56);
        uint checksum = ReadU32(bytes, optional + 64);

        if (imageBase == 0)
        {
            Fail("PE image base is zero");
        }

        if (imageBase % 0x1000 != 0)
        {
            Fail($"PE image base 0x{HexLower(imageBase)} is not page aligned");
        }

        if (sectionCount == 0)
        {
            Fail("PE has no sections");
        }

        long sectionTable = optional + optionalSize;
        var sections = new List<PeSection>();
        for (int i = 0; i < sectionCount; i += 1)
        {
            long baseOffset = sectionTable + i * 40L;
            if (baseOffset + 40 > bytes.Length)
            {
                Fail("section table runs past end of file");
            }

            string name = Ascii(bytes, baseOffset, 8).TrimEnd('\0');
            sections.Add(new PeSection
            {
                Name = name,
                VirtualSize = ReadU32(bytes, baseOffset + 8),
                VirtualAddress = ReadU32(bytes, baseOffset + 12),
            });
        }

        return new PeInfo
        {
            Bytes = bytes,
            Machine = machine,
            SectionCount = sectionCount,
            Timestamp = timestamp,
            EntryRva = entryRva,
            ImageBase = imageBase,
            SizeOfImage = sizeOfImage,
            Checksum = checksum,
            Sections = sections,
            Sha256 = SHA256.HashData(bytes),
        };
    }

    private static byte[] PeFingerprint(PeInfo pe)
    {
        uint[] fields = { pe.Machine, pe.Timestamp, pe.SizeOfImage, pe.Checksum, pe.EntryRva, pe.SectionCount };
        var buffer = new byte[24];
        for (int i = 0; i < fields.Length; i += 1)
        {
            WriteU32(buffer, i * 4, fields[i]);
        }

        return buffer;
    }

    private static PeSection? FindSection(PeInfo pe, BigInteger rva)
    {
        foreach (PeSection section in pe.Sections)
        {
            if (rva >= section.VirtualAddress && rva < new BigInteger(section.VirtualAddress) + section.VirtualSize)
            {
                return section;
            }
        }

        return null;
    }

    private static void WriteUleb(List<byte> buffer, BigInteger value)
    {
        if (value < 0)
        {
            Fail("uleb128 cannot encode a negative value");
        }

        BigInteger current = value;
        while (true)
        {
            int b = (int)(current & 0x7f);
            current >>= 7;
            if (current.IsZero)
            {
                buffer.Add((byte)b);
                return;
            }

            buffer.Add((byte)(b | 0x80));
        }
    }

    private static long NextFreeId(List<LedgerRow> ledgerRows, string band)
    {
        long max = band == "function" ? 0 : DataIdBase - 1;
        foreach (LedgerRow row in ledgerRows)
        {
            if (row.Band == band && row.Id > max)
            {
                max = row.Id;
            }
        }

        return max + 1;
    }

    private static List<LedgerRow> ReadLedger(string filePath, BigInteger imageBase, uint sizeOfImage)
    {
        if (!File.Exists(filePath))
        {
            Fail($"frozen ledger not found: {filePath}; run once with --init-ledger to publish the current assignment");
        }

        string text = string.Join("\n", Regex.Split(ToolCommon.ReadText(filePath), "\\r?\\n")
            .Where(line => !line.StartsWith("#", StringComparison.Ordinal)));
        List<List<string>> parsed = Ck2AlCsv.Parse(text);
        if (parsed.Count < 2)
        {
            Fail($"frozen ledger is empty: {filePath}");
        }

        Dictionary<string, int> lcol = ColumnIndex(parsed[0]);
        foreach (string required in new[] { "id", "band", "kind", "symbol", "address" })
        {
            if (!lcol.ContainsKey(required))
            {
                Fail($"frozen ledger is missing column {required}");
            }
        }

        var output = new List<LedgerRow>();
        var byAddress = new HashSet<BigInteger>();
        long lastId = 0;
        for (int i = 1; i < parsed.Count; i += 1)
        {
            List<string> r = parsed[i];
            if (r.Count == 1 && r[0] == "")
            {
                continue;
            }

            if (r.Count != parsed[0].Count)
            {
                Fail($"ledger row {i + 1} has {r.Count} fields, expected {parsed[0].Count}");
            }

            string idText = r[lcol["id"]];
            if (!Regex.IsMatch(idText, "^[0-9]+$"))
            {
                Fail($"ledger row {i + 1}: bad id {ToolCommon.JsonQuote(idText)}");
            }

            double idNumber;
            if (!double.TryParse(idText, NumberStyles.None, CultureInfo.InvariantCulture, out idNumber))
            {
                idNumber = double.PositiveInfinity;
            }

            bool safe = !double.IsNaN(idNumber) && !double.IsInfinity(idNumber) &&
                        Math.Truncate(idNumber) == idNumber && Math.Abs(idNumber) <= 9007199254740991d;
            if (!safe || idNumber < 1)
            {
                Fail($"ledger row {i + 1}: id out of range");
            }

            long id = (long)idNumber;
            if (id <= lastId)
            {
                Fail($"ledger row {i + 1}: ids must strictly ascend ({lastId} -> {id})");
            }

            lastId = id;
            string band = r[lcol["band"]];
            if (band != "function" && band != "data")
            {
                Fail($"ledger row {i + 1}: bad band {ToolCommon.JsonQuote(band)}");
            }

            if ((band == "function") != (id < DataIdBase))
            {
                Fail($"ledger row {i + 1}: id {id} is not in the {band} band");
            }

            string symbol = r[lcol["symbol"]];
            if (symbol.Length == 0)
            {
                Fail($"ledger row {i + 1}: empty symbol");
            }

            string addressText = r[lcol["address"]];
            if (!Regex.IsMatch(addressText, "^0x[0-9a-f]+$", RegexOptions.IgnoreCase))
            {
                Fail($"ledger row {i + 1}: bad address {ToolCommon.JsonQuote(addressText)}");
            }

            BigInteger address = ParseHex(addressText);
            if (address < imageBase || address >= imageBase + sizeOfImage)
            {
                Fail($"ledger row {i + 1}: address 0x{HexLower(address)} is outside the image");
            }

            if (!byAddress.Add(address))
            {
                Fail($"ledger row {i + 1}: duplicate address {addressText}");
            }

            output.Add(new LedgerRow
            {
                Id = id,
                Band = band,
                Kind = r[lcol["kind"]],
                Symbol = symbol,
                Address = address,
            });
        }

        return output;
    }

    private static void WriteAtomic(string filePath, byte[] data)
    {
        string temp = filePath + ".tmp";
        File.WriteAllBytes(temp, data);
        File.Move(temp, filePath, true);
    }

    private static string RenderLedger(List<LedgerRow> ledgerRows)
    {
        var builder = new StringBuilder();
        builder.Append("# CK2AL frozen id ledger. Append-only: an id, once published, keeps its address and band.\n");
        builder.Append("# An id and its address are the promise; a symbol or kind at a frozen address may be corrected in\n");
        builder.Append("# place (a better miner name, a reclassification) and both are rewritten here. A symbol that\n");
        builder.Append("# reappears at a different address is a move and fails the generator. Bands: function ids 1..199999\n");
        builder.Append("# (the first run's 1-based rank in the pinned exe's entry sort, then appended); data ids 200000..\n");
        builder.Append("# (the first run's vtable/global address order, then appended above the highest ever issued). A new\n");
        builder.Append("# symbol takes the next free id in its band, whatever its address. Columns: id,band,kind,symbol,address.\n");
        builder.Append(Ck2AlCsv.Line(new[] { "id", "band", "kind", "symbol", "address" }));
        foreach (LedgerRow row in ledgerRows.OrderBy(row => row.Id))
        {
            builder.Append(Ck2AlCsv.Line(new[]
            {
                row.Id.ToString(CultureInfo.InvariantCulture),
                row.Band,
                row.Kind,
                row.Symbol,
                CsvAddress(row.Address),
            }));
        }

        return builder.ToString();
    }

    private static void WriteLedger(string filePath, List<LedgerRow> ledgerRows)
    {
        WriteAtomic(filePath, Utf8.GetBytes(RenderLedger(ledgerRows)));
    }

    private static void RequireAscii(string where, string column, string value, int limit)
    {
        if (value.Length > limit)
        {
            Fail($"{where}: {column} exceeds {limit} chars");
        }

        foreach (char ch in value)
        {
            if (ch < 0x20 || ch > 0x7e)
            {
                Fail($"{where}: {column} is not printable ASCII");
            }
        }
    }

    private static void ValidateNameRow(NameRow row, int line)
    {
        string where = $"curated names row {line} (id {row.Id})";
        if (row.Name.Length > 0 && (!NamePattern.IsMatch(row.Name) || SyntheticPrefix.IsMatch(row.Name)))
        {
            Fail($"{where}: invalid name '{row.Name}'");
        }

        if (row.Role.Length > 0 && Array.IndexOf(AllowedRoles, row.Role) < 0)
        {
            Fail($"{where}: invalid role '{row.Role}'");
        }

        if (row.Owner.Length > 0 && (!NamePattern.IsMatch(row.Owner) || SyntheticPrefix.IsMatch(row.Owner)))
        {
            Fail($"{where}: invalid owner '{row.Owner}'");
        }

        if (row.Keyword.Length > 0 && !KeywordPattern.IsMatch(row.Keyword))
        {
            Fail($"{where}: invalid keyword '{row.Keyword}'");
        }

        RequireAscii(where, "type", row.Type, 100);
        RequireAscii(where, "params", row.Params, 200);
        RequireAscii(where, "signature", row.Signature, 200);
        RequireAscii(where, "summary", row.Summary, 160);
        if (row.Summary.Length > 0 && BannedText.IsMatch(row.Summary))
        {
            Fail($"{where}: summary contains banned text: {row.Summary}");
        }

        if (row.Signature.Length > 0 && BannedText.IsMatch(row.Signature))
        {
            Fail($"{where}: signature contains banned text: {row.Signature}");
        }

        if (row.Type.Length > 0 && BannedText.IsMatch(row.Type))
        {
            Fail($"{where}: type contains banned text: {row.Type}");
        }

        if (row.Params.Length > 0 && BannedText.IsMatch(row.Params))
        {
            Fail($"{where}: params contains banned text: {row.Params}");
        }

        if (row.Source.Length > 0)
        {
            foreach (string token in row.Source.Split('|'))
            {
                if (!AllowedSourceTokens.Contains(token))
                {
                    Fail($"{where}: unknown source token '{token}'");
                }
            }
        }

        if (row.Confidence.Length > 0)
        {
            if (!double.TryParse(row.Confidence, NumberStyles.Float, CultureInfo.InvariantCulture, out double confidence) ||
                !double.IsFinite(confidence) || confidence < 0 || confidence > 1)
            {
                Fail($"{where}: invalid confidence '{row.Confidence}'");
            }
        }

        if (row.Provenance.Length > 0 && !LocatorPattern.IsMatch(row.Provenance))
        {
            Fail($"{where}: invalid provenance '{row.Provenance}'");
        }
    }

    private static List<NameRow> ReadNames(string filePath, Dictionary<long, LedgerRow> ledgerById)
    {
        if (!File.Exists(filePath))
        {
            Fail($"curated names not found: {filePath}");
        }

        List<List<string>> parsed = Ck2AlCsv.Parse(ToolCommon.ReadText(filePath));
        if (parsed.Count == 0)
        {
            Fail($"curated names file is empty: {filePath}");
        }

        List<string> header = parsed[0].Select(cell => cell.Trim()).ToList();
        if (header.Count != NamesColumns.Length || !header.SequenceEqual(NamesColumns, StringComparer.Ordinal))
        {
            Fail($"curated names header must be exactly: {NamesHeader}");
        }

        var names = new List<NameRow>();
        var nameOwners = new Dictionary<string, long>(StringComparer.Ordinal);
        long previous = 0;
        for (int i = 1; i < parsed.Count; i += 1)
        {
            List<string> cells = parsed[i];
            if (cells.Count == 1 && cells[0] == "")
            {
                continue;
            }

            if (cells.Count != NamesColumns.Length)
            {
                Fail($"curated names row {i + 1}: has {cells.Count} fields, expected {NamesColumns.Length}");
            }

            string idText = cells[0].Trim();
            long id = 0;
            if (!Regex.IsMatch(idText, "^[0-9]+$") ||
                !long.TryParse(idText, NumberStyles.None, CultureInfo.InvariantCulture, out id))
            {
                Fail($"curated names row {i + 1}: bad id {ToolCommon.JsonQuote(idText)}");
            }

            if (!ledgerById.TryGetValue(id, out LedgerRow? ledgerRow))
            {
                Fail($"curated names row {i + 1}: unknown id {id}");
            }

            if (id <= previous)
            {
                Fail($"curated names row {i + 1}: ids must strictly ascend ({previous} -> {id})");
            }

            previous = id;
            var row = new NameRow
            {
                Id = id,
                Address = cells[1].Trim(),
                Name = cells[2].Trim(),
                Role = cells[3].Trim(),
                Owner = cells[4].Trim(),
                Keyword = cells[5].Trim(),
                Type = cells[6].Trim(),
                Params = cells[7].Trim(),
                Signature = cells[8].Trim(),
                Summary = cells[9].Trim(),
                Source = cells[10].Trim(),
                Confidence = cells[11].Trim(),
                Provenance = cells[12].Trim(),
            };
            string ledgerAddress = CsvAddress(ledgerRow.Address);
            if (row.Address != ledgerAddress)
            {
                Fail($"curated names row {i + 1}: id {id} address {row.Address} differs from the ledger {ledgerAddress}");
            }

            ValidateNameRow(row, i + 1);
            if (row.Name.Length > 0 && !nameOwners.TryAdd(row.Name, id))
            {
                Fail($"curated names row {i + 1}: duplicate name '{row.Name}' (already used by id {nameOwners[row.Name]})");
            }

            names.Add(row);
        }

        return names;
    }

    private static void CheckNameAgreement(
        List<NameRow> names,
        Dictionary<long, LedgerRow> ledgerById,
        Dictionary<BigInteger, string> globalNames,
        Dictionary<BigInteger, string> vtableClassNames)
    {
        foreach (NameRow row in names)
        {
            if (row.Name.Length == 0)
            {
                continue;
            }

            BigInteger address = ledgerById[row.Id].Address;
            if (globalNames.TryGetValue(address, out string? globalName) && globalName != row.Name)
            {
                Fail($"curated names id {row.Id}: name '{row.Name}' disagrees with globals.csv name '{globalName}' " +
                     $"at 0x{HexUpper(address)}");
            }

            if (vtableClassNames.TryGetValue(address, out string? className) && className != row.Name)
            {
                Fail($"curated names id {row.Id}: name '{row.Name}' disagrees with vtable class_name '{className}' " +
                     $"at 0x{HexUpper(address)}");
            }
        }
    }

    private static void ApplyNames(
        List<NameRow> names,
        Dictionary<long, LedgerRow> ledgerById,
        Dictionary<BigInteger, Row> currentByAddress)
    {
        foreach (NameRow name in names)
        {
            BigInteger address = ledgerById[name.Id].Address;
            if (!currentByAddress.TryGetValue(address, out Row? row))
            {
                continue;
            }

            if (name.Name.Length > 0)
            {
                row.Name = name.Name;
            }

            row.Role = name.Role;
            row.Owner = name.Owner;
            row.Keyword = name.Keyword;
            row.Type = name.Type;
            row.Params = name.Params;
            row.Signature = name.Signature;
            row.Summary = name.Summary;
            row.Provenance = name.Provenance;
            row.Confidence = name.Confidence;
            row.Source = name.Source;
        }
    }

    private static int OrderOf(string[] order, string value)
    {
        int index = Array.IndexOf(order, value);
        return index < 0 ? order.Length : index;
    }

    private static string MarkdownCell(string value)
    {
        return value.Replace("|", "\\|");
    }

    private static string RenderIndex(List<Row> allRows, Dictionary<long, NameRow> namesById)
    {
        var groups = new List<(string Kind, string Role, List<Row> Rows)>();
        var groupIndex = new Dictionary<string, int>(StringComparer.Ordinal);
        var documentedByKind = new Dictionary<string, int>(StringComparer.Ordinal);
        var totalByKind = new Dictionary<string, int>(StringComparer.Ordinal);
        int documented = 0;
        foreach (Row row in allRows)
        {
            totalByKind[row.Kind] = totalByKind.TryGetValue(row.Kind, out int total) ? total + 1 : 1;
            if (!namesById.TryGetValue(row.Id, out NameRow? name))
            {
                continue;
            }

            documented += 1;
            documentedByKind[row.Kind] = documentedByKind.TryGetValue(row.Kind, out int count) ? count + 1 : 1;
            string key = row.Kind + "\0" + name.Role;
            if (!groupIndex.TryGetValue(key, out int position))
            {
                position = groups.Count;
                groupIndex[key] = position;
                groups.Add((row.Kind, name.Role, new List<Row>()));
            }

            groups[position].Rows.Add(row);
        }

        List<(string Kind, string Role, List<Row> Rows)> ordered = groups
            .OrderBy(group => OrderOf(KindOrder, group.Kind))
            .ThenBy(group => group.Kind, StringComparer.Ordinal)
            .ThenBy(group => OrderOf(RoleOrder, group.Role))
            .ThenBy(group => group.Role, StringComparer.Ordinal)
            .ToList();

        var builder = new StringBuilder();
        builder.Append("# CK2AL index\n\n");
        builder.Append($"CK2 3.3.3.0 address library: {documented} documented ids, " +
                       $"{allRows.Count - documented} anonymous, {allRows.Count} total.\n\n");
        builder.Append("Documented rows come from `ck2al/gen/names.csv`, grouped by kind and role. " +
                       "Columns: `id` | `address` | `signature` | `name` | `keyword` | `owner` | `summary` | " +
                       "`source` | `confidence`.\n");
        foreach ((string kind, string role, List<Row> rows) in ordered)
        {
            string roleLabel = role.Length == 0 ? "unassigned" : role;
            builder.Append($"\n## {kind} / {roleLabel} ({rows.Count})\n\n");
            builder.Append("| id | address | signature | name | keyword | owner | summary | source | confidence |\n");
            builder.Append("| ---: | --- | --- | --- | --- | --- | --- | --- | --- |\n");
            foreach (Row row in rows)
            {
                NameRow name = namesById[row.Id];
                builder.Append("| ")
                    .Append(row.Id.ToString(CultureInfo.InvariantCulture)).Append(" | ")
                    .Append(CsvAddress(row.Entry)).Append(" | ")
                    .Append(MarkdownCell(name.Signature)).Append(" | ")
                    .Append(MarkdownCell(name.Name)).Append(" | ")
                    .Append(MarkdownCell(name.Keyword)).Append(" | ")
                    .Append(MarkdownCell(name.Owner)).Append(" | ")
                    .Append(MarkdownCell(name.Summary)).Append(" | ")
                    .Append(MarkdownCell(name.Source)).Append(" | ")
                    .Append(MarkdownCell(name.Confidence)).Append(" |\n");
            }
        }

        int anonymous = allRows.Count - documented;
        builder.Append("\n## Anonymous ids\n\n");
        builder.Append($"{anonymous} ids have no curated row in `ck2al/gen/names.csv`.\n\n");
        builder.Append("| kind | documented | anonymous | total |\n");
        builder.Append("| --- | ---: | ---: | ---: |\n");
        foreach (string kind in totalByKind.Keys
                     .OrderBy(value => OrderOf(KindOrder, value))
                     .ThenBy(value => value, StringComparer.Ordinal))
        {
            int total = totalByKind[kind];
            int docs = documentedByKind.TryGetValue(kind, out int value) ? value : 0;
            builder.Append($"| {kind} | {docs} | {total - docs} | {total} |\n");
        }

        builder.Append($"| **all** | **{documented}** | **{anonymous}** | **{allRows.Count}** |\n");
        return builder.ToString();
    }

    private static void WriteHelp(TextWriter output)
    {
        output.WriteLine("usage: Ck2se.Tools ck2al-generate --exe <CK2game.exe> [--index <csv>] [--vtables <csv>] " +
                         "[--globals <csv>] [--ledger <csv>] [--names <csv>] [--out <dir>] [--check] [--init-ledger]");
        output.WriteLine("  --exe          path to the CK2 3.3.3 CK2game.exe (or set CK2_GAME_EXE); required");
        output.WriteLine("  --index        function index CSV (default ck2al/gen/function-index.csv)");
        output.WriteLine("  --vtables      vtable census CSV (default ck2net/gen/census/vtable-classes.csv)");
        output.WriteLine("  --globals      globals CSV (default ck2al/gen/globals.csv)");
        output.WriteLine("  --ledger       frozen ledger CSV (default ck2al/gen/ledger.csv)");
        output.WriteLine("  --names        curated names CSV (default ck2al/gen/names.csv)");
        output.WriteLine("  --out          output directory for the views (default ck2al/gen/out)");
        output.WriteLine("  --check        write nothing; compare the outputs byte-for-byte with the committed files");
        output.WriteLine("  --init-ledger  create the frozen ledger from this run's address order; " +
                         "refuses when the ledger already exists");
    }

    private static string? NextValue(string[] flags, ref int index)
    {
        if (index + 1 < flags.Length)
        {
            index += 1;
            return flags[index];
        }

        index = flags.Length;
        return null;
    }

    public static int Run(string root, string[] flags)
    {
        return Run(root, flags, Console.Out, Console.Error);
    }

    public static int Run(string root, string[] flags, TextWriter output, TextWriter error)
    {
        try
        {
            return Execute(root, flags, output, error);
        }
        catch (Failure failure)
        {
            error.WriteLine("[ck2al] error: " + failure.Message);
            return 1;
        }
    }

    private static int Execute(string root, string[] flags, TextWriter output, TextWriter error)
    {
        string? exeArg = null;
        string? indexArg = null;
        string? vtablesArg = null;
        string? globalsArg = null;
        string? ledgerArg = null;
        string? namesArg = null;
        string? outArg = null;
        bool initLedger = false;
        bool check = false;
        for (int i = 0; i < flags.Length; i += 1)
        {
            string a = flags[i];
            switch (a)
            {
                case "--exe":
                    exeArg = NextValue(flags, ref i);
                    break;
                case "--index":
                    indexArg = NextValue(flags, ref i);
                    break;
                case "--vtables":
                    vtablesArg = NextValue(flags, ref i);
                    break;
                case "--globals":
                    globalsArg = NextValue(flags, ref i);
                    break;
                case "--ledger":
                    ledgerArg = NextValue(flags, ref i);
                    break;
                case "--names":
                    namesArg = NextValue(flags, ref i);
                    break;
                case "--out":
                    outArg = NextValue(flags, ref i);
                    break;
                case "--init-ledger":
                    initLedger = true;
                    break;
                case "--check":
                    check = true;
                    break;
                case "--help":
                case "-h":
                    WriteHelp(output);
                    return 0;
                default:
                    Fail($"unknown argument: {a}");
                    break;
            }
        }

        string? exePath = exeArg ?? Environment.GetEnvironmentVariable("CK2_GAME_EXE");
        if (string.IsNullOrEmpty(exePath))
        {
            Fail("no game executable given: pass --exe <path to CK2game.exe> or set CK2_GAME_EXE " +
                 "(CK2 3.3.3 is required to regenerate the address library)");
        }

        if (check && initLedger)
        {
            Fail("--init-ledger cannot be combined with --check");
        }

        string genDir = Path.Combine(root, "ck2al", "gen");
        string indexPath = indexArg ?? Path.Combine(genDir, "function-index.csv");
        string vtablePath = vtablesArg ?? Path.Combine(root, "ck2net", "gen", "census", "vtable-classes.csv");
        string globalsPath = globalsArg ?? Path.Combine(genDir, "globals.csv");
        string ledgerPath = ledgerArg ?? Path.Combine(genDir, "ledger.csv");
        string namesPath = namesArg ?? Path.Combine(genDir, "names.csv");
        string outDir = outArg ?? Path.Combine(genDir, "out");
        string distDir = Path.Combine(root, "ck2al", "dist");

        PeInfo pe = ParsePe(exePath);
        byte[] fingerprint = PeFingerprint(pe);
        byte[] hostSha = pe.Sha256;
        BigInteger imageBase = pe.ImageBase;

        if (!File.Exists(indexPath))
        {
            Fail($"function index not found: {indexPath}");
        }

        List<List<string>> table = Ck2AlCsv.Parse(ToolCommon.ReadText(indexPath));
        if (table.Count < 2)
        {
            Fail($"function index is empty: {indexPath}");
        }

        List<string> header = table[0];
        Dictionary<string, int> col = ColumnIndex(header);
        foreach (string required in new[]
                 {
                     "entry", "name", "size", "is_thunk", "is_external", "name_source", "section", "tu",
                 })
        {
            if (!col.ContainsKey(required))
            {
                Fail($"function index is missing column {required}");
            }
        }

        var rows = new List<Row>();
        var seen = new HashSet<BigInteger>();
        for (int i = 1; i < table.Count; i += 1)
        {
            List<string> r = table[i];
            if (r.Count != header.Count)
            {
                Fail($"row {i + 1} has {r.Count} fields, expected {header.Count}");
            }

            string entryText = r[col["entry"]];
            if (!Regex.IsMatch(entryText, "^0x[0-9a-f]+$", RegexOptions.IgnoreCase))
            {
                Fail($"row {i + 1}: bad entry {ToolCommon.JsonQuote(entryText)}");
            }

            BigInteger entry = ParseHex(entryText);
            if (!seen.Add(entry))
            {
                Fail($"duplicate entry 0x{HexLower(entry)}");
            }

            if (entry < imageBase)
            {
                Fail($"entry 0x{HexLower(entry)} is below image base 0x{HexLower(imageBase)}");
            }

            if (entry >= imageBase + pe.SizeOfImage)
            {
                Fail($"entry 0x{HexLower(entry)} is outside the image " +
                     $"(size 0x{pe.SizeOfImage.ToString("x", CultureInfo.InvariantCulture)})");
            }

            BigInteger rva = entry - imageBase;
            if (rva > MaxU32)
            {
                Fail($"rva for 0x{HexLower(entry)} does not fit uint32");
            }

            PeSection? section = FindSection(pe, rva);
            if (section is null)
            {
                Fail($"entry 0x{HexLower(entry)} (rva 0x{HexLower(rva)}) is not inside any section");
            }

            if (r[col["section"]] != section.Name)
            {
                Fail($"entry 0x{HexLower(entry)}: index section {r[col["section"]]} != PE section {section.Name}");
            }

            bool isThunk = r[col["is_thunk"]] == "1";
            bool isExternal = r[col["is_external"]] == "1";
            string name = r[col["name"]];
            string kind = name.StartsWith("Unwind@", StringComparison.Ordinal)
                ? "seh_unwind"
                : isExternal
                    ? "import_stub"
                    : isThunk
                        ? "thunk"
                        : "function";
            rows.Add(new Row
            {
                Entry = entry,
                Rva = rva,
                Name = name,
                Source = r[col["name_source"]],
                Kind = kind,
                Size = r[col["size"]],
                Tu = r[col["tu"]],
                Section = section.Name,
            });
        }

        rows.Sort((a, b) => a.Entry.CompareTo(b.Entry));
        if (rows.Count == 0)
        {
            Fail("function index has no data rows");
        }

        if ((long)rows.Count > 0xffffffffL)
        {
            Fail("too many rows for a uint32 count");
        }

        foreach (Row row in rows)
        {
            row.Band = "function";
        }

        bool peEntryMatchesIndex = rows.Any(r => r.Entry == imageBase + pe.EntryRva);
        if (!peEntryMatchesIndex)
        {
            Fail($"PE entry point 0x{HexLower(imageBase + pe.EntryRva)} is not in the index");
        }

        var functionEntries = new HashSet<BigInteger>(rows.Select(r => r.Entry));
        var dataRows = new List<Row>();
        var dataAddresses = new HashSet<BigInteger>();

        void AddDataRow(BigInteger entry, string name, string kind, string source, string size, string tu)
        {
            if (entry < imageBase)
            {
                Fail($"{kind} {name} at 0x{HexLower(entry)} is below the image base");
            }

            if (entry >= imageBase + pe.SizeOfImage)
            {
                Fail($"{kind} {name} at 0x{HexLower(entry)} is outside the image");
            }

            if (!dataAddresses.Add(entry))
            {
                Fail($"duplicate data address 0x{HexLower(entry)} ({kind} {name})");
            }

            if (functionEntries.Contains(entry))
            {
                Fail($"{kind} {name} at 0x{HexLower(entry)} is already a function id; " +
                     "the data band cannot duplicate it");
            }

            BigInteger rva = entry - imageBase;
            if (rva > MaxU32)
            {
                Fail($"rva for data symbol 0x{HexLower(entry)} does not fit uint32");
            }

            PeSection? section = FindSection(pe, rva);
            if (section is null)
            {
                Fail($"data symbol {name} (rva 0x{HexLower(rva)}) is not inside any section");
            }

            dataRows.Add(new Row
            {
                Entry = entry,
                Rva = rva,
                Name = name,
                Source = source,
                Kind = kind,
                Band = "data",
                Size = size,
                Tu = tu,
                Section = section.Name,
            });
        }

        if (!File.Exists(vtablePath))
        {
            Fail($"vtable CSV not found: {vtablePath}");
        }

        List<List<string>> vtableTable = Ck2AlCsv.Parse(ToolCommon.ReadText(vtablePath));
        if (vtableTable.Count < 2)
        {
            Fail($"vtable CSV is empty: {vtablePath}");
        }

        Dictionary<string, int> vcol = ColumnIndex(vtableTable[0]);
        foreach (string required in new[] { "vtable", "class_name", "vtable_label", "own_length" })
        {
            if (!vcol.ContainsKey(required))
            {
                Fail($"vtable CSV is missing column {required}");
            }
        }

        var vtables = new Dictionary<BigInteger, VtableInfo>();
        var vtableClassNames = new Dictionary<BigInteger, string>();
        for (int i = 1; i < vtableTable.Count; i += 1)
        {
            List<string> r = vtableTable[i];
            string? text = CellAt(r, vcol["vtable"]);
            if (string.IsNullOrEmpty(text))
            {
                continue;
            }

            if (!Regex.IsMatch(text, "^0x[0-9a-f]+$", RegexOptions.IgnoreCase))
            {
                Fail($"vtable CSV row {i + 1}: bad address {ToolCommon.JsonQuote(text)}");
            }

            BigInteger entry = ParseHex(text);
            string? slotsCell = CellAt(r, vcol["own_length"]);
            double slotsNumber = slotsCell is null ? double.NaN : ToolCommon.JsNumber(slotsCell);
            if (!ToolCommon.IsInteger(slotsNumber) || slotsNumber <= 0)
            {
                Fail($"vtable CSV row {i + 1}: bad own_length {JsonCell(slotsCell)}");
            }

            long slots = (long)slotsNumber;
            string? className = CellAt(r, vcol["class_name"]);
            if (vtables.TryGetValue(entry, out VtableInfo? current))
            {
                current.Slots = Math.Max(current.Slots, slots);
                if (current.ClassName.Length == 0 && !string.IsNullOrEmpty(className))
                {
                    current.ClassName = className;
                }
            }
            else
            {
                vtables[entry] = new VtableInfo
                {
                    ClassName = className ?? "",
                    Label = CellAt(r, vcol["vtable_label"]) ?? "",
                    Slots = slots,
                };
            }
        }

        foreach (KeyValuePair<BigInteger, VtableInfo> pair in vtables)
        {
            VtableInfo value = pair.Value;
            if (value.ClassName.Length > 0)
            {
                vtableClassNames[pair.Key] = value.ClassName;
            }

            string name = value.ClassName.Length > 0
                ? value.ClassName
                : value.Label.Length > 0
                    ? value.Label
                    : $"vtable_0x{HexLower(pair.Key)}";
            AddDataRow(pair.Key, name, "vtable", VTablesLabel,
                (value.Slots * PointerSize).ToString(CultureInfo.InvariantCulture), "");
        }

        if (!File.Exists(globalsPath))
        {
            Fail($"globals CSV not found: {globalsPath}");
        }

        List<List<string>> globalsTable = Ck2AlCsv.Parse(ToolCommon.ReadText(globalsPath));
        if (globalsTable.Count < 2)
        {
            Fail($"globals CSV is empty: {globalsPath}");
        }

        Dictionary<string, int> gcol = ColumnIndex(globalsTable[0]);
        foreach (string required in new[] { "address", "name", "source" })
        {
            if (!gcol.ContainsKey(required))
            {
                Fail($"globals CSV is missing column {required}");
            }
        }

        var globalNames = new Dictionary<BigInteger, string>();
        for (int i = 1; i < globalsTable.Count; i += 1)
        {
            List<string> r = globalsTable[i];
            string? addressText = CellAt(r, gcol["address"]);
            if (string.IsNullOrEmpty(addressText))
            {
                continue;
            }

            if (!Regex.IsMatch(addressText, "^0x[0-9a-f]+$", RegexOptions.IgnoreCase))
            {
                Fail($"globals CSV row {i + 1}: bad address {ToolCommon.JsonQuote(addressText)}");
            }

            string? name = CellAt(r, gcol["name"]);
            if (string.IsNullOrEmpty(name))
            {
                Fail($"globals CSV row {i + 1}: empty name");
            }

            string kind = "";
            if (gcol.TryGetValue("kind", out int kindColumn))
            {
                kind = (CellAt(r, kindColumn) ?? "").Trim();
            }

            BigInteger address = ParseHex(addressText);
            AddDataRow(address, name, kind.Length == 0 ? "global" : kind,
                CellAt(r, gcol["source"]) ?? "undefined", "", "");
            globalNames[address] = name;
        }

        if (dataRows.Count == 0)
        {
            Fail("no data symbols were collected");
        }

        dataRows.Sort((a, b) => a.Entry.CompareTo(b.Entry));

        if (initLedger)
        {
            if (File.Exists(ledgerPath))
            {
                Fail($"frozen ledger already exists: {ledgerPath}; ids are published and a re-freeze is a " +
                     "build-level decision - remove the file deliberately to publish a new assignment");
            }

            for (int i = 0; i < rows.Count; i += 1)
            {
                rows[i].Id = i + 1;
            }

            if (rows.Count >= DataIdBase)
            {
                Fail($"function ids run past the data band start {DataIdBase}");
            }

            for (int i = 0; i < dataRows.Count; i += 1)
            {
                dataRows[i].Id = DataIdBase + i;
            }

            List<LedgerRow> initial = rows.Concat(dataRows)
                .OrderBy(r => r.Id)
                .Select(r => new LedgerRow
                {
                    Id = r.Id,
                    Band = r.Band,
                    Kind = r.Kind,
                    Symbol = r.Name,
                    Address = r.Entry,
                })
                .ToList();
            var initialById = new Dictionary<long, LedgerRow>();
            foreach (LedgerRow row in initial)
            {
                initialById[row.Id] = row;
            }

            List<NameRow> initialNames = ReadNames(namesPath, initialById);
            CheckNameAgreement(initialNames, initialById, globalNames, vtableClassNames);
            WriteLedger(ledgerPath, initial);
            output.WriteLine($"[ck2al] ledger     published {initial.Count} ids for the first time");
        }

        List<LedgerRow> ledger = ReadLedger(ledgerPath, imageBase, pe.SizeOfImage);
        List<Row> currentRows = rows.Concat(dataRows).ToList();
        var currentByAddress = new Dictionary<BigInteger, Row>();
        foreach (Row row in currentRows)
        {
            if (currentByAddress.ContainsKey(row.Entry))
            {
                Fail($"duplicate address 0x{HexLower(row.Entry)} across the bands");
            }

            currentByAddress[row.Entry] = row;
        }

        var ledgerById = new Dictionary<long, LedgerRow>();
        foreach (LedgerRow l in ledger)
        {
            ledgerById[l.Id] = l;
        }

        List<NameRow> nameRows = ReadNames(namesPath, ledgerById);
        CheckNameAgreement(nameRows, ledgerById, globalNames, vtableClassNames);
        ApplyNames(nameRows, ledgerById, currentByAddress);
        var namesById = new Dictionary<long, NameRow>();
        foreach (NameRow name in nameRows)
        {
            namesById[name.Id] = name;
        }

        var missing = new List<LedgerRow>();
        var renames = new List<Rename>();
        foreach (LedgerRow l in ledger)
        {
            if (!currentByAddress.TryGetValue(l.Address, out Row? current))
            {
                missing.Add(l);
            }
            else if (current.Band != l.Band)
            {
                Fail($"published id {l.Id} at 0x{HexUpper(l.Address)} is a {l.Band} symbol, " +
                     $"this generation produces a {current.Band} one; the address changed hands");
            }
            else
            {
                current.Id = l.Id;
                if (current.Name != l.Symbol || current.Kind != l.Kind)
                {
                    renames.Add(new Rename
                    {
                        Id = l.Id,
                        Address = l.Address,
                        FromSymbol = l.Symbol,
                        ToSymbol = current.Name,
                        FromKind = l.Kind,
                        ToKind = current.Kind,
                    });
                    l.Symbol = current.Name;
                    l.Kind = current.Kind;
                }
            }
        }

        var publishableAddresses = new HashSet<BigInteger>(ledger.Select(l => l.Address));
        List<Row> unclaimed = currentRows.Where(r => !publishableAddresses.Contains(r.Entry)).ToList();

        var ledgerSymbolCount = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (LedgerRow l in ledger)
        {
            ledgerSymbolCount[l.Symbol] = ledgerSymbolCount.TryGetValue(l.Symbol, out int count) ? count + 1 : 1;
        }

        foreach (LedgerRow l in missing)
        {
            List<Row> candidates = unclaimed.Where(r => r.Name == l.Symbol).ToList();
            int symbolCount = ledgerSymbolCount.TryGetValue(l.Symbol, out int count) ? count : 0;
            if (candidates.Count == 1 && symbolCount == 1)
            {
                Row moved = candidates[0];
                long nextFree = NextFreeId(ledger, moved.Band);
                Fail($"symbol {l.Symbol} moved: id {l.Id} at 0x{HexUpper(l.Address)} -> " +
                     $"0x{HexUpper(moved.Entry)} (would take id {nextFree}); " +
                     "a moved id is a build-level decision, never a regeneration side effect");
            }

            if (candidates.Count > 0)
            {
                string where = string.Join(", ", candidates.Select(r => "0x" + HexUpper(r.Entry)));
                if (symbolCount > 1)
                {
                    Fail($"published id {l.Id} ({l.Symbol} at 0x{HexUpper(l.Address)}) is not " +
                         $"produced by this generation; {l.Symbol} is not unique in the ledger, so the new one at " +
                         $"{where} cannot be attributed to it");
                }

                Fail($"published id {l.Id} ({l.Symbol} at 0x{HexUpper(l.Address)}) is not " +
                     $"produced by this generation; {l.Symbol} appears at {where} as well, so the move is ambiguous");
            }

            Fail($"published id {l.Id} ({l.Symbol} at 0x{HexUpper(l.Address)}) is not produced " +
                 "by this generation; a regeneration never retires an id");
        }

        List<Row> newRows = unclaimed.OrderBy(r => r.Entry).ToList();
        long nextFunctionId = NextFreeId(ledger, "function");
        long nextDataId = NextFreeId(ledger, "data");
        var appended = new List<LedgerRow>();
        foreach (Row row in newRows)
        {
            if (row.Band == "function")
            {
                if (nextFunctionId >= DataIdBase)
                {
                    Fail($"function id {nextFunctionId} crosses into the data band at {DataIdBase}");
                }

                row.Id = nextFunctionId++;
            }
            else
            {
                row.Id = nextDataId++;
            }

            appended.Add(new LedgerRow
            {
                Id = row.Id,
                Band = row.Band,
                Kind = row.Kind,
                Symbol = row.Name,
                Address = row.Entry,
            });
        }

        List<LedgerRow> ledgerRows = ledger.Concat(appended).ToList();

        // Function records keep the ascending varint stream, so a function id's rva must ascend in id order.
        List<Row> functionRows = rows.OrderBy(r => r.Id).ToList();
        for (int i = 1; i < functionRows.Count; i += 1)
        {
            if (functionRows[i].Rva <= functionRows[i - 1].Rva)
            {
                Fail($"function {functionRows[i].Name} at 0x{HexLower(functionRows[i].Entry)} would descend below " +
                     $"{functionRows[i - 1].Name}; function records keep the ascending varint stream, so a function " +
                     "below a published one is a build-level decision");
            }
        }

        dataRows.Sort((a, b) => a.Id.CompareTo(b.Id));
        List<Row> allRows = rows.Concat(dataRows).OrderBy(r => r.Id).ToList();
        for (int i = 1; i < allRows.Count; i += 1)
        {
            if (allRows[i].Id <= allRows[i - 1].Id)
            {
                Fail($"record stream is not strictly ascending by id: {allRows[i - 1].Id} -> {allRows[i].Id} " +
                     $"({allRows[i].Kind} {allRows[i].Name})");
            }
        }

        var symbolIds = new Dictionary<string, List<long>>(StringComparer.Ordinal);
        foreach (Row row in allRows)
        {
            if (!symbolIds.TryGetValue(row.Name, out List<long>? ids))
            {
                ids = new List<long>();
                symbolIds[row.Name] = ids;
            }

            ids.Add(row.Id);
        }

        foreach (NameRow name in nameRows)
        {
            if (name.Name.Length == 0)
            {
                continue;
            }

            if (symbolIds.TryGetValue(name.Name, out List<long>? ids) &&
                (ids.Count != 1 || ids[0] != name.Id))
            {
                string also = string.Join(", ", ids.Where(id => id != name.Id)
                    .Select(id => id.ToString(CultureInfo.InvariantCulture)));
                Fail($"curated names id {name.Id}: name '{name.Name}' is not unique in the ledger (also id {also})");
            }
        }

        if ((long)allRows.Count > 0xffffffffL)
        {
            Fail("too many rows for a uint32 count");
        }

        var headerBytes = new byte[HeaderSize];
        Array.Copy(Magic, 0, headerBytes, 0, Magic.Length);
        int fixedStart = Magic.Length;
        int o = 0;
        void PutU32(int relative, uint value)
        {
            WriteU32(headerBytes, fixedStart + relative, value);
        }

        PutU32(o, FormatVersion);
        o += 4;
        for (int i = 0; i < GameVersion.Length; i += 1)
        {
            PutU32(o + i * 4, (uint)GameVersion[i]);
        }

        o += 16;
        PutU32(o, PointerSize);
        o += 4;
        for (int i = 0; i < 8; i += 1)
        {
            headerBytes[fixedStart + o + i] = (byte)((imageBase >> (8 * i)) & 0xff);
        }

        o += 8;
        PutU32(o, (uint)allRows.Count);
        o += 4;
        Array.Copy(hostSha, 0, headerBytes, fixedStart + o, 32);
        o += 32;
        PutU32(o, (uint)pe.Bytes.Length);
        o += 4;
        Array.Copy(fingerprint, 0, headerBytes, fixedStart + o, 24);
        o += 24;
        if (o != HeaderSize - Magic.Length)
        {
            Fail($"header layout bug: wrote {o} of {HeaderSize - Magic.Length} bytes");
        }

        var records = new List<byte>();
        BigInteger prevId = BigInteger.Zero;
        BigInteger prevFunctionRva = BigInteger.Zero;
        foreach (Row row in allRows)
        {
            WriteUleb(records, new BigInteger(row.Id) - prevId);
            if (row.Band == "function")
            {
                WriteUleb(records, row.Rva - prevFunctionRva);
                prevFunctionRva = row.Rva;
            }
            else
            {
                uint rva = (uint)row.Rva;
                records.Add((byte)(rva & 0xff));
                records.Add((byte)((rva >> 8) & 0xff));
                records.Add((byte)((rva >> 16) & 0xff));
                records.Add((byte)((rva >> 24) & 0xff));
            }

            prevId = new BigInteger(row.Id);
        }

        var finalBin = new byte[headerBytes.Length + records.Count];
        Array.Copy(headerBytes, 0, finalBin, 0, headerBytes.Length);
        records.CopyTo(finalBin, headerBytes.Length);

        string binPath = Path.Combine(distDir, $"ck2al-{GameVersionLabel}.bin");
        string manifestPath = Path.Combine(outDir, "ck2al-manifest.csv");
        var manifestBuilder = new StringBuilder();
        manifestBuilder.Append(Ck2AlCsv.Line(new[]
        {
            "id", "entry", "rva", "best_name", "source", "kind", "size", "tu", "section",
            "role", "owner", "keyword", "type", "params", "signature", "summary", "provenance", "confidence",
        }));
        foreach (Row r in allRows)
        {
            manifestBuilder.Append(Ck2AlCsv.Line(new[]
            {
                r.Id.ToString(CultureInfo.InvariantCulture),
                CsvAddress(r.Entry),
                CsvAddress(r.Rva),
                r.Name,
                r.Source,
                r.Kind,
                r.Size,
                r.Tu,
                r.Section,
                r.Role,
                r.Owner,
                r.Keyword,
                r.Type,
                r.Params,
                r.Signature,
                r.Summary,
                r.Provenance,
                r.Confidence,
            }));
        }

        string manifest = manifestBuilder.ToString();

        string dataPath = Path.Combine(outDir, "ck2al-data.csv");
        var dataBuilder = new StringBuilder();
        dataBuilder.Append(Ck2AlCsv.Line(new[]
        {
            "id", "address", "rva", "name", "kind", "source",
            "role", "owner", "keyword", "type", "params", "signature", "summary", "provenance", "confidence",
        }));
        foreach (Row r in dataRows)
        {
            dataBuilder.Append(Ck2AlCsv.Line(new[]
            {
                r.Id.ToString(CultureInfo.InvariantCulture),
                CsvAddress(r.Entry),
                CsvAddress(r.Rva),
                r.Name,
                r.Kind,
                r.Source,
                r.Role,
                r.Owner,
                r.Keyword,
                r.Type,
                r.Params,
                r.Signature,
                r.Summary,
                r.Provenance,
                r.Confidence,
            }));
        }

        string dataCsv = dataBuilder.ToString();

        string relibPath = Path.Combine(outDir, $"ck2al-{GameVersionLabel}.csv");
        var relibBuilder = new StringBuilder();
        relibBuilder.Append("id,offset\n");
        foreach (Row r in allRows)
        {
            relibBuilder.Append(r.Id.ToString(CultureInfo.InvariantCulture))
                .Append(",0x")
                .Append(HexUpper(r.Rva))
                .Append('\n');
        }

        string relib = relibBuilder.ToString();

        string indexMdPath = Path.Combine(outDir, "ck2al-index.md");
        string indexMd = RenderIndex(allRows, namesById);
        string ledgerText = RenderLedger(ledgerRows);
        var outputs = new List<OutputFile>
        {
            new() { Path = binPath, Data = finalBin },
            new() { Path = manifestPath, Data = Utf8.GetBytes(manifest) },
            new() { Path = dataPath, Data = Utf8.GetBytes(dataCsv) },
            new() { Path = relibPath, Data = Utf8.GetBytes(relib) },
            new() { Path = indexMdPath, Data = Utf8.GetBytes(indexMd) },
            new() { Path = ledgerPath, Data = Utf8.GetBytes(ledgerText) },
        };

        if (check)
        {
            string? firstDrift = null;
            int driftCount = 0;
            foreach (OutputFile item in outputs)
            {
                byte[]? existing;
                try
                {
                    existing = File.ReadAllBytes(item.Path);
                }
                catch
                {
                    existing = null;
                }

                if (existing is null || !existing.AsSpan().SequenceEqual(item.Data))
                {
                    driftCount += 1;
                    firstDrift ??= item.Path;
                    error.WriteLine($"[ck2al] drift      {item.Path}");
                }
            }

            if (driftCount > 0)
            {
                Fail($"--check failed: {firstDrift} differs from this generation " +
                     $"({driftCount} of {outputs.Count} outputs differ)");
            }

            output.WriteLine($"[ck2al] check      OK: {outputs.Count} committed outputs match this generation");
            return 0;
        }

        Directory.CreateDirectory(outDir);
        Directory.CreateDirectory(distDir);

        // The bin lands before the ledger: a published id with no artifact is worse than an artifact the next
        // run reproduces with the same deterministic ids.
        WriteAtomic(binPath, finalBin);
        WriteAtomic(manifestPath, Utf8.GetBytes(manifest));
        WriteAtomic(dataPath, Utf8.GetBytes(dataCsv));
        WriteAtomic(relibPath, Utf8.GetBytes(relib));
        WriteAtomic(indexMdPath, Utf8.GetBytes(indexMd));
        WriteAtomic(ledgerPath, Utf8.GetBytes(ledgerText));
        foreach (Rename rename in renames)
        {
            string at = $"id {rename.Id} at 0x{HexUpper(rename.Address)}";
            if (rename.FromSymbol != rename.ToSymbol)
            {
                output.WriteLine($"[ck2al] rename     {at}: {rename.FromSymbol} -> {rename.ToSymbol}");
            }

            if (rename.FromKind != rename.ToKind)
            {
                output.WriteLine($"[ck2al] rekind     {at}: {rename.FromKind} -> {rename.ToKind}");
            }
        }

        var kinds = new List<KeyValuePair<string, int>>();
        var kindIndex = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (Row row in allRows)
        {
            if (kindIndex.TryGetValue(row.Kind, out int kindPosition))
            {
                kinds[kindPosition] = new KeyValuePair<string, int>(row.Kind, kinds[kindPosition].Value + 1);
            }
            else
            {
                kindIndex[row.Kind] = kinds.Count;
                kinds.Add(new KeyValuePair<string, int>(row.Kind, 1));
            }
        }

        string kindsJson = "{" + string.Join(",", kinds.Select(pair =>
            ToolCommon.JsonQuote(pair.Key) + ":" + pair.Value.ToString(CultureInfo.InvariantCulture))) + "}";
        long rawRecordBytes = allRows.Count * 16L;
        double ratio = 100.0 * records.Count / rawRecordBytes;
        string binSha = Convert.ToHexString(SHA256.HashData(finalBin)).ToLowerInvariant();

        output.WriteLine($"[ck2al] exe        {exePath}");
        output.WriteLine($"[ck2al] host       {pe.Bytes.Length} bytes, sha256 {Convert.ToHexString(hostSha).ToLowerInvariant()}");
        output.WriteLine($"[ck2al] pe         machine 0x{pe.Machine.ToString("x", CultureInfo.InvariantCulture)}, " +
                         $"sections {pe.SectionCount}, timestamp {pe.Timestamp}, " +
                         $"sizeOfImage 0x{pe.SizeOfImage.ToString("x", CultureInfo.InvariantCulture)}, " +
                         $"checksum 0x{pe.Checksum.ToString("x", CultureInfo.InvariantCulture)}, " +
                         $"entry 0x{HexLower(imageBase + pe.EntryRva)}");
        output.WriteLine($"[ck2al] image base 0x{HexLower(imageBase)} (from PE optional header)");
        output.WriteLine($"[ck2al] format     {FormatVersion} (function rva deltas, data absolute u32 rvas)");
        output.WriteLine($"[ck2al] names      {nameRows.Count} curated rows, " +
                         $"{nameRows.Count(row => row.Name.Length > 0)} named symbols");
        output.WriteLine($"[ck2al] ledger     {ledgerRows.Count} published ids, {appended.Count} new this run");
        output.WriteLine($"[ck2al] functions  {rows.Count}, ids {functionRows[0].Id}..{functionRows[functionRows.Count - 1].Id}");
        output.WriteLine($"[ck2al] data       {dataRows.Count}, ids {dataRows[0].Id}..{dataRows[dataRows.Count - 1].Id}");
        output.WriteLine($"[ck2al] kinds      {kindsJson}");
        output.WriteLine($"[ck2al] records    {records.Count} bytes packed from {rawRecordBytes} raw " +
                         $"({ratio.ToString("F1", CultureInfo.InvariantCulture)}% of 16 B/pair)");
        output.WriteLine($"[ck2al] bin        {finalBin.Length} bytes, sha256 {binSha}");
        output.WriteLine($"[ck2al] wrote      {binPath}");
        output.WriteLine($"[ck2al] wrote      {manifestPath}");
        output.WriteLine($"[ck2al] wrote      {dataPath}");
        output.WriteLine($"[ck2al] wrote      {relibPath}");
        output.WriteLine($"[ck2al] wrote      {indexMdPath}");
        return 0;
    }
}
