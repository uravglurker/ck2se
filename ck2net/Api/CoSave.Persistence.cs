using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace Ck2Net.Api
{
    internal sealed class SaveIdentity
    {
        internal string Scheme = string.Empty;
        internal string Checksum = string.Empty;
        internal string SaveName = string.Empty;
        internal long SaveSize;
    }

    internal static partial class CoSave
    {
        internal const int FormatVersion = 1;

        private const string SchemePayloadChecksum = "payload-checksum";
        private const string SchemeZipCrc32Size = "zip-crc32-size";

        private static readonly Regex ChecksumTag =
            new("checksum=\"([0-9a-fA-F]{32})\"", RegexOptions.CultureInvariant);

        private sealed class PendingLoad
        {
            internal PendingLoad(string absolutePath, SaveIdentity identity)
            {
                AbsolutePath = absolutePath;
                Identity = identity;
            }

            internal string AbsolutePath { get; }

            internal SaveIdentity Identity { get; }
        }

        private sealed class ParsedCoSave
        {
            internal SaveIdentity Identity = new();
            internal Dictionary<string, ModSection> Sections = new(StringComparer.Ordinal);
        }

        private static PendingLoad? _pending;

        /// <summary>The co-save file that belongs to a save: the full save path with `.cosave` appended.</summary>
        internal static string CosavePath(string absoluteSavePath) => absoluteSavePath + ".cosave";

        /// <summary>SessionReset: drops every mod section and any pending load state.</summary>
        internal static void Clear()
        {
            lock (Gate)
            {
                Sections.Clear();
                _pending = null;
            }
            CustomModifierStore.Reset();
            DynamicModifierStore.Reset();
        }

        /// <summary>LoadBegin: clears the store, computes the save identity from the file on disk and remembers it for LoadEnd.</summary>
        internal static void LoadBegin(string? absoluteSavePath)
        {
            if (string.IsNullOrWhiteSpace(absoluteSavePath))
            {
                Clear();
                return;
            }
            string path = absoluteSavePath!;
            lock (Gate)
            {
                Sections.Clear();
                _pending = null;
            }
            CustomModifierStore.Reset();
            DynamicModifierStore.Reset();
            SaveIdentity? identity = ComputeIdentity(path, out string? problem);
            if (identity is null)
            {
                Say($"co-save: save '{OneLine(Leaf(path))}' unreadable: {OneLine(problem)}");
                return;
            }
            lock (Gate)
            {
                _pending = new PendingLoad(path, identity);
            }
        }

        /// <summary>LoadEnd: attaches the co-save beside the save whose identity was remembered at LoadBegin, or leaves the store empty.</summary>
        internal static void LoadEnd(string? absoluteSavePath, bool ironman)
        {
            if (ironman)
            {
                Clear();
                Say("co-save: ironman load: the co-save store is cleared and no co-save is loaded");
                return;
            }
            PendingLoad? pending;
            lock (Gate)
            {
                pending = _pending;
            }
            if (string.IsNullOrWhiteSpace(absoluteSavePath) || pending is null)
            {
                Clear();
                return;
            }

            SaveIdentity current = pending.Identity;
            string saveName = current.SaveName;
            string cosavePath = CosavePath(pending.AbsolutePath);
            DeleteStaleTemp(cosavePath + ".tmp");
            if (!File.Exists(cosavePath))
            {
                Clear();
                Say($"co-save: no co-save beside {OneLine(saveName)}");
                return;
            }
            if (!TryParseCoSave(cosavePath, saveName, out ParsedCoSave? parsed, out string? line))
            {
                Clear();
                Say(line ?? $"co-save: {saveName}.cosave is unreadable: unknown error");
                return;
            }
            if (!string.Equals(parsed!.Identity.Scheme, current.Scheme, StringComparison.Ordinal) ||
                !string.Equals(parsed.Identity.Checksum, current.Checksum, StringComparison.Ordinal))
            {
                Clear();
                Say($"co-save refused: checksum {OneLine(parsed.Identity.Checksum)} != {OneLine(current.Checksum)}");
                return;
            }
            bool renamed = !string.Equals(parsed.Identity.SaveName, current.SaveName, StringComparison.Ordinal);
            string storedName = parsed.Identity.SaveName;
            lock (Gate)
            {
                Sections.Clear();
                foreach (KeyValuePair<string, ModSection> pair in parsed.Sections)
                    Sections[pair.Key] = pair.Value;
                _pending = null;
            }
            CustomModifierStore.Loaded();
            DynamicModifierStore.Loaded();
            if (renamed)
                Say($"co-save: was written for {OneLine(storedName)}, loading {OneLine(current.SaveName)}");
        }

        /// <summary>Written (result 0) and AutoWritten: builds the document, mirrors the autosave rotation and replaces the co-save atomically.</summary>
        internal static void Save(string? absoluteSavePath, int result, bool ironman, bool autosave)
        {
            if (result != 0)
                return;
            if (string.IsNullOrWhiteSpace(absoluteSavePath))
            {
                Say("co-save: the save path is empty - the co-save was not written");
                return;
            }
            string savePath = absoluteSavePath!;
            string saveName = Leaf(savePath);
            if (ironman)
            {
                Say($"co-save: ironman save '{OneLine(saveName)}': the co-save was not written");
                return;
            }
            SaveIdentity? identity = ComputeIdentity(savePath, out string? problem);
            if (identity is null)
            {
                Say($"co-save: save '{OneLine(saveName)}' unreadable: {OneLine(problem)} - the co-save was not written");
                return;
            }
            byte[] document = BuildDocument(identity, out List<string> logs);
            foreach (string logLine in logs)
                Say(logLine);
            if (autosave && IsFixedAutosaveLeaf(savePath))
                RotateAutosaveCosaves(Path.GetDirectoryName(savePath) ?? string.Empty);
            WriteAtomic(CosavePath(savePath), document);
        }

        private static string Leaf(string path)
        {
            try
            {
                return Path.GetFileName(path);
            }
            catch (ArgumentException)
            {
                return path;
            }
        }

        private static bool IsFixedAutosaveLeaf(string savePath) =>
            string.Equals(Leaf(savePath), "autosave.ck2", StringComparison.OrdinalIgnoreCase);

        private static void DeleteStaleTemp(string tmpPath)
        {
            try
            {
                if (File.Exists(tmpPath))
                    File.Delete(tmpPath);
            }
            catch (Exception)
            {
                // A temp file that cannot be removed now is overwritten by the next write.
            }
        }

        private static void RotateAutosaveCosaves(string directory)
        {
            if (directory.Length == 0)
                directory = ".";
            string auto = Path.Combine(directory, "autosave.ck2.cosave");
            string old = Path.Combine(directory, "oldautosave.ck2.cosave");
            string older = Path.Combine(directory, "olderautosave.ck2.cosave");
            try
            {
                if (!File.Exists(auto))
                    return;
                if (File.Exists(old))
                {
                    if (File.Exists(older))
                    {
                        File.Delete(older);
                        SayInfo("co-save: dropped 'olderautosave.ck2.cosave'");
                    }
                    File.Move(old, older, overwrite: true);
                    SayInfo("co-save: rotated 'oldautosave.ck2.cosave' -> 'olderautosave.ck2.cosave'");
                }
                File.Move(auto, old, overwrite: true);
                SayInfo("co-save: rotated 'autosave.ck2.cosave' -> 'oldautosave.ck2.cosave'");
            }
            catch (Exception exception)
            {
                Say($"co-save: could not rotate the autosave co-saves in '{OneLine(directory)}': {OneLine(exception.Message)}");
            }
        }

        private static void WriteAtomic(string cosavePath, byte[] document)
        {
            string tmpPath = cosavePath + ".tmp";
            try
            {
                using (var stream = new FileStream(tmpPath, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    stream.Write(document, 0, document.Length);
                    stream.Flush(flushToDisk: true);
                }
                File.Move(tmpPath, cosavePath, overwrite: true);
                SayInfo($"co-save: wrote '{OneLine(cosavePath)}' ({document.Length.ToString(CultureInfo.InvariantCulture)} bytes)");
            }
            catch (Exception exception)
            {
                try
                {
                    if (File.Exists(tmpPath))
                        File.Delete(tmpPath);
                }
                catch (Exception)
                {
                }
                Say($"co-save: could not write '{OneLine(cosavePath)}': {OneLine(exception.Message)}");
            }
        }

        private static byte[] BuildDocument(SaveIdentity identity, out List<string> logs)
        {
            logs = new List<string>();
            using var stream = new MemoryStream();
            using (var writer = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = false }))
            {
                writer.WriteStartObject();
                writer.WriteNumber("format", FormatVersion);
                writer.WriteStartObject("identity");
                writer.WriteString("scheme", identity.Scheme);
                writer.WriteString("checksum", identity.Checksum);
                writer.WriteString("saveName", identity.SaveName);
                writer.WriteNumber("saveSize", identity.SaveSize);
                writer.WriteEndObject();
                writer.WriteStartObject("mods");
                lock (Gate)
                {
                    var modIds = new List<string>(Sections.Keys);
                    modIds.Sort(StringComparer.Ordinal);
                    foreach (string mod in modIds)
                    {
                        ModSection section = Sections[mod];
                        writer.WriteStartObject(mod);
                        writer.WriteStartObject("global");
                        var globalKeys = new List<string>(section.Global.Keys);
                        globalKeys.Sort(StringComparer.Ordinal);
                        foreach (string key in globalKeys)
                        {
                            if (!TrySerializeEntry(section.Global[key], mod, CoSaveEntityKind.Character, -1, key,
                                    logs, out string typeName, out string raw))
                                continue;
                            writer.WritePropertyName(key);
                            WriteRecord(writer, typeName, raw);
                        }
                        writer.WriteEndObject();
                        writer.WriteStartObject("entities");
                        for (int kindIndex = 0; kindIndex < 3; ++kindIndex)
                        {
                            var kind = (CoSaveEntityKind)kindIndex;
                            writer.WriteStartObject(KindName(kind));
                            var ids = new List<int>(section.Entities[kindIndex].Keys);
                            ids.Sort();
                            foreach (int id in ids)
                            {
                                Dictionary<string, Entry> keys = section.Entities[kindIndex][id];
                                writer.WriteStartObject(id.ToString(CultureInfo.InvariantCulture));
                                var sortedKeys = new List<string>(keys.Keys);
                                sortedKeys.Sort(StringComparer.Ordinal);
                                foreach (string key in sortedKeys)
                                {
                                    if (!TrySerializeEntry(keys[key], mod, kind, id, key, logs,
                                            out string typeName, out string raw))
                                        continue;
                                    writer.WritePropertyName(key);
                                    WriteRecord(writer, typeName, raw);
                                }
                                writer.WriteEndObject();
                            }
                            writer.WriteEndObject();
                        }
                        writer.WriteEndObject();
                        writer.WriteEndObject();
                    }
                }
                writer.WriteEndObject();
                writer.WriteEndObject();
            }
            return stream.ToArray();
        }

        private static void WriteRecord(Utf8JsonWriter writer, string typeName, string raw)
        {
            writer.WriteStartObject();
            writer.WriteString("type", typeName);
            writer.WritePropertyName("value");
            writer.WriteRawValue(raw, skipInputValidation: true);
            writer.WriteEndObject();
        }

        private static bool TrySerializeEntry(Entry entry, string mod, CoSaveEntityKind kind, int entityId,
            string key, List<string> logs, out string typeName, out string raw)
        {
            if (entry.State == EntryState.Live)
            {
                Type type = entry.DeclaredType!;
                typeName = TypeText(type);
                try
                {
                    raw = JsonSerializer.Serialize(entry.Live, type, Json) ?? "null";
                    return true;
                }
                catch (Exception exception)
                {
                    logs.Add(SerializeError(mod, kind, entityId, key, type, exception));
                    raw = "null";
                    return false;
                }
            }
            typeName = entry.TypeName ?? string.Empty;
            raw = entry.Blob ?? "null";
            return true;
        }

        private static bool Fail(string saveName, string reason, out string? line)
        {
            line = $"co-save: {OneLine(saveName)}.cosave is unreadable: {reason}";
            return false;
        }

        private static bool TryParseCoSave(string cosavePath, string saveName, out ParsedCoSave? parsed,
            out string? line)
        {
            parsed = null;
            line = null;
            JsonDocument document;
            try
            {
                using var stream = new FileStream(cosavePath, FileMode.Open, FileAccess.Read, FileShare.Read);
                document = JsonDocument.Parse(stream, new JsonDocumentOptions
                {
                    AllowTrailingCommas = false,
                    CommentHandling = JsonCommentHandling.Disallow,
                });
            }
            catch (Exception exception)
            {
                line = $"co-save: {OneLine(saveName)}.cosave is unreadable: {OneLine(exception.Message)}";
                return false;
            }

            using (document)
            {
                try
                {
                    JsonElement root = document.RootElement;
                    if (root.ValueKind != JsonValueKind.Object)
                        return Fail(saveName, "the document is not an object", out line);
                    if (!root.TryGetProperty("format", out JsonElement formatElement) ||
                        formatElement.ValueKind != JsonValueKind.Number ||
                        !formatElement.TryGetInt32(out int format))
                        return Fail(saveName, "missing or non-integer format", out line);
                    if (format > FormatVersion)
                    {
                        line = $"co-save refused: format {format.ToString(CultureInfo.InvariantCulture)} is newer than this build ({FormatVersion.ToString(CultureInfo.InvariantCulture)})";
                        return false;
                    }
                    if (format != FormatVersion)
                        return Fail(saveName,
                            $"unsupported format {format.ToString(CultureInfo.InvariantCulture)}", out line);

                    if (!root.TryGetProperty("identity", out JsonElement identityElement) ||
                        identityElement.ValueKind != JsonValueKind.Object)
                        return Fail(saveName, "identity is missing or not an object", out line);
                    var identity = new SaveIdentity();
                    if (!TryString(identityElement, "scheme", out string scheme) || scheme.Length == 0)
                        return Fail(saveName, "identity.scheme is missing or not a string", out line);
                    if (!TryString(identityElement, "checksum", out string checksum) || checksum.Length == 0)
                        return Fail(saveName, "identity.checksum is missing or not a string", out line);
                    if (!TryString(identityElement, "saveName", out string storedName))
                        return Fail(saveName, "identity.saveName is missing or not a string", out line);
                    if (!identityElement.TryGetProperty("saveSize", out JsonElement sizeElement) ||
                        sizeElement.ValueKind != JsonValueKind.Number ||
                        !sizeElement.TryGetInt64(out long saveSize) || saveSize < 0)
                        return Fail(saveName, "identity.saveSize is missing or not a number", out line);
                    identity.Scheme = scheme;
                    identity.Checksum = checksum;
                    identity.SaveName = storedName;
                    identity.SaveSize = saveSize;

                    if (!root.TryGetProperty("mods", out JsonElement modsElement) ||
                        modsElement.ValueKind != JsonValueKind.Object)
                        return Fail(saveName, "mods is missing or not an object", out line);
                    var sections = new Dictionary<string, ModSection>(StringComparer.Ordinal);
                    foreach (JsonProperty modProperty in modsElement.EnumerateObject())
                    {
                        if (modProperty.Name.Length == 0)
                            return Fail(saveName, "a mod section has an empty id", out line);
                        if (modProperty.Value.ValueKind != JsonValueKind.Object)
                            return Fail(saveName, $"mod section '{OneLine(modProperty.Name)}' is not an object", out line);
                        var section = new ModSection();
                        JsonElement modObject = modProperty.Value;
                        if (modObject.TryGetProperty("global", out JsonElement globalElement))
                        {
                            if (globalElement.ValueKind != JsonValueKind.Object)
                                return Fail(saveName,
                                    $"mod '{OneLine(modProperty.Name)}' global is not an object", out line);
                            if (!TryParseKeyMap(globalElement, section.Global, saveName, out line))
                                return false;
                        }
                        if (modObject.TryGetProperty("entities", out JsonElement entitiesElement))
                        {
                            if (entitiesElement.ValueKind != JsonValueKind.Object)
                                return Fail(saveName,
                                    $"mod '{OneLine(modProperty.Name)}' entities is not an object", out line);
                            foreach (JsonProperty kindProperty in entitiesElement.EnumerateObject())
                            {
                                CoSaveEntityKind kind;
                                if (string.Equals(kindProperty.Name, "character", StringComparison.Ordinal))
                                    kind = CoSaveEntityKind.Character;
                                else if (string.Equals(kindProperty.Name, "province", StringComparison.Ordinal))
                                    kind = CoSaveEntityKind.Province;
                                else if (string.Equals(kindProperty.Name, "title", StringComparison.Ordinal))
                                    kind = CoSaveEntityKind.Title;
                                else
                                    return Fail(saveName,
                                        $"unknown entity kind '{OneLine(kindProperty.Name)}'", out line);
                                if (kindProperty.Value.ValueKind != JsonValueKind.Object)
                                    return Fail(saveName,
                                        $"entities.{kindProperty.Name} is not an object", out line);
                                foreach (JsonProperty idProperty in kindProperty.Value.EnumerateObject())
                                {
                                    if (!TryParseEntityId(kind, idProperty.Name, out int id))
                                        return Fail(saveName,
                                            $"invalid {KindName(kind)} id '{OneLine(idProperty.Name)}'", out line);
                                    if (idProperty.Value.ValueKind != JsonValueKind.Object)
                                        return Fail(saveName,
                                            $"{KindName(kind)} {id} is not an object", out line);
                                    var keys = new Dictionary<string, Entry>(StringComparer.Ordinal);
                                    if (!TryParseKeyMap(idProperty.Value, keys, saveName, out line))
                                        return false;
                                    section.Entities[(int)kind][id] = keys;
                                    foreach (string key in keys.Keys)
                                    {
                                        if (!section.Index[(int)kind].TryGetValue(key, out SortedSet<int>? set))
                                        {
                                            set = new SortedSet<int>();
                                            section.Index[(int)kind][key] = set;
                                        }
                                        set.Add(id);
                                    }
                                }
                            }
                        }
                        sections[modProperty.Name] = section;
                    }
                    parsed = new ParsedCoSave { Identity = identity, Sections = sections };
                    return true;
                }
                catch (Exception exception)
                {
                    line = $"co-save: {OneLine(saveName)}.cosave is unreadable: {OneLine(exception.Message)}";
                    return false;
                }
            }
        }

        private static bool TryString(JsonElement element, string name, out string value)
        {
            value = string.Empty;
            if (!element.TryGetProperty(name, out JsonElement property) ||
                property.ValueKind != JsonValueKind.String)
                return false;
            value = property.GetString() ?? string.Empty;
            return true;
        }

        private static bool TryParseKeyMap(JsonElement mapElement, Dictionary<string, Entry> target,
            string saveName, out string? line)
        {
            line = null;
            foreach (JsonProperty keyProperty in mapElement.EnumerateObject())
            {
                if (keyProperty.Name.Length == 0)
                    return Fail(saveName, "a stored key is empty", out line);
                if (keyProperty.Value.ValueKind != JsonValueKind.Object)
                    return Fail(saveName, $"key '{OneLine(keyProperty.Name)}' is not an object", out line);
                JsonElement record = keyProperty.Value;
                if (!TryString(record, "type", out string typeName))
                    return Fail(saveName,
                        $"key '{OneLine(keyProperty.Name)}' has no type string", out line);
                if (!record.TryGetProperty("value", out JsonElement valueElement))
                    return Fail(saveName,
                        $"key '{OneLine(keyProperty.Name)}' has no value", out line);
                target[keyProperty.Name] = new Entry
                {
                    State = EntryState.Blob,
                    TypeName = typeName,
                    Blob = valueElement.GetRawText(),
                };
            }
            return true;
        }

        private static bool TryParseEntityId(CoSaveEntityKind kind, string text, out int id)
        {
            id = 0;
            if (text.Length == 0 || (text.Length > 1 && text[0] == '0'))
                return false;
            if (!int.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out id))
                return false;
            if (!string.Equals(id.ToString(CultureInfo.InvariantCulture), text, StringComparison.Ordinal))
                return false;
            return kind == CoSaveEntityKind.Title ? id >= 0 : id > 0;
        }

        /// <summary>Computes the save's own identity from the file on disk: the payload tail's checksum tag, else the ZIP central directory's CRC32 and size.</summary>
        internal static SaveIdentity? ComputeIdentity(string absoluteSavePath, out string? problem)
        {
            problem = null;
            try
            {
                using var file = new FileStream(absoluteSavePath, FileMode.Open, FileAccess.Read, FileShare.Read);
                long length = file.Length;
                string saveName = Path.GetFileName(absoluteSavePath);
                byte[] head = new byte[2];
                int headRead = ReadAt(file, 0, head, 2);
                if (headRead == 2 && head[0] == (byte)'P' && head[1] == (byte)'K')
                    return ZipIdentity(file, saveName, length, out problem);

                long tailStart = Math.Max(0, length - 64);
                var tail = new byte[Math.Max(0, length - tailStart)];
                int tailRead = ReadAt(file, tailStart, tail, tail.Length);
                if (tailRead > 0 && TryChecksumInTail(tail, tailRead, out string checksum))
                {
                    return new SaveIdentity
                    {
                        Scheme = SchemePayloadChecksum,
                        Checksum = checksum,
                        SaveName = saveName,
                        SaveSize = length,
                    };
                }
                problem = "no checksum tag in the save tail";
                return null;
            }
            catch (Exception exception)
            {
                problem = OneLine(exception.Message);
                return null;
            }
        }

        private static int ReadAt(Stream stream, long offset, byte[] buffer, int count)
        {
            if (count <= 0)
                return 0;
            stream.Seek(offset, SeekOrigin.Begin);
            int total = 0;
            while (total < count)
            {
                int read = stream.Read(buffer, total, count - total);
                if (read <= 0)
                    break;
                total += read;
            }
            return total;
        }

        private static bool TryChecksumInTail(byte[] buffer, int length, out string checksum)
        {
            checksum = string.Empty;
            if (length <= 0)
                return false;
            string text = Encoding.ASCII.GetString(buffer, 0, length);
            MatchCollection matches = ChecksumTag.Matches(text);
            if (matches.Count == 0)
                return false;
            checksum = matches[matches.Count - 1].Groups[1].Value.ToLowerInvariant();
            return true;
        }

        private sealed class ZipEntry
        {
            internal string Name = string.Empty;
            internal int Method;
            internal uint Crc32;
            internal uint CompressedSize;
            internal uint UncompressedSize;
            internal long LocalHeaderOffset;
        }

        private static SaveIdentity? ZipIdentity(FileStream file, string saveName, long length, out string? problem)
        {
            problem = null;
            if (!TryFindZipPayload(file, length, saveName, out ZipEntry? entry, out problem))
                return null;
            string? checksum = null;
            try
            {
                if (entry!.Method == 0)
                    checksum = StoredTailChecksum(file, entry);
                else if (entry.Method == 8)
                    checksum = DeflatedTailChecksum(file, entry);
            }
            catch (Exception)
            {
                checksum = null;
            }
            if (checksum != null)
            {
                return new SaveIdentity
                {
                    Scheme = SchemePayloadChecksum,
                    Checksum = checksum,
                    SaveName = saveName,
                    SaveSize = length,
                };
            }
            return new SaveIdentity
            {
                Scheme = SchemeZipCrc32Size,
                Checksum = entry!.Crc32.ToString("x8", CultureInfo.InvariantCulture) + ":" +
                    entry.UncompressedSize.ToString(CultureInfo.InvariantCulture),
                SaveName = saveName,
                SaveSize = length,
            };
        }

        private static bool TryFindZipPayload(FileStream file, long length, string saveName, out ZipEntry? entry,
            out string? problem)
        {
            entry = null;
            problem = null;
            if (length < 22)
            {
                problem = "ZIP is too short";
                return false;
            }
            int tailLength = (int)Math.Min(length, 22 + 65535);
            var tail = new byte[tailLength];
            ReadAt(file, length - tailLength, tail, tailLength);
            int eocd = -1;
            for (int index = tailLength - 22; index >= 0; --index)
            {
                if (tail[index] != 0x50 || tail[index + 1] != 0x4b ||
                    tail[index + 2] != 0x05 || tail[index + 3] != 0x06)
                    continue;
                int commentLength = BinaryPrimitives.ReadUInt16LittleEndian(tail.AsSpan(index + 20, 2));
                if (index + 22 + commentLength != tailLength)
                    continue;
                eocd = index;
                break;
            }
            if (eocd < 0)
            {
                problem = "ZIP has no end-of-central-directory record";
                return false;
            }
            uint cdSize = BinaryPrimitives.ReadUInt32LittleEndian(tail.AsSpan(eocd + 12, 4));
            uint cdOffset = BinaryPrimitives.ReadUInt32LittleEndian(tail.AsSpan(eocd + 16, 4));
            if (cdSize == 0 || cdSize > 64 * 1024 * 1024 || (long)cdOffset + cdSize > length)
            {
                problem = "ZIP central directory is out of range";
                return false;
            }
            var directory = new byte[cdSize];
            ReadAt(file, cdOffset, directory, directory.Length);
            var entries = new List<ZipEntry>();
            int position = 0;
            while (position + 46 <= directory.Length)
            {
                if (BinaryPrimitives.ReadUInt32LittleEndian(directory.AsSpan(position, 4)) != 0x02014b50)
                    break;
                var zipEntry = new ZipEntry
                {
                    Method = BinaryPrimitives.ReadUInt16LittleEndian(directory.AsSpan(position + 10, 2)),
                    Crc32 = BinaryPrimitives.ReadUInt32LittleEndian(directory.AsSpan(position + 16, 4)),
                    CompressedSize = BinaryPrimitives.ReadUInt32LittleEndian(directory.AsSpan(position + 20, 4)),
                    UncompressedSize = BinaryPrimitives.ReadUInt32LittleEndian(directory.AsSpan(position + 24, 4)),
                    LocalHeaderOffset = BinaryPrimitives.ReadUInt32LittleEndian(directory.AsSpan(position + 42, 4)),
                };
                int nameLength = BinaryPrimitives.ReadUInt16LittleEndian(directory.AsSpan(position + 28, 2));
                int extraLength = BinaryPrimitives.ReadUInt16LittleEndian(directory.AsSpan(position + 30, 2));
                int commentLength = BinaryPrimitives.ReadUInt16LittleEndian(directory.AsSpan(position + 32, 2));
                if (position + 46 + nameLength > directory.Length)
                    break;
                zipEntry.Name = Encoding.UTF8.GetString(directory, position + 46, nameLength);
                entries.Add(zipEntry);
                position += 46 + nameLength + extraLength + commentLength;
            }
            if (entries.Count == 0)
            {
                problem = "ZIP central directory has no entries";
                return false;
            }

            ZipEntry? chosen = null;
            foreach (ZipEntry candidate in entries)
            {
                if (string.Equals(candidate.Name, saveName, StringComparison.OrdinalIgnoreCase))
                {
                    chosen = candidate;
                    break;
                }
            }
            if (chosen is null)
            {
                foreach (ZipEntry candidate in entries)
                {
                    if (string.Equals(candidate.Name, "meta", StringComparison.OrdinalIgnoreCase))
                        continue;
                    if (!candidate.Name.EndsWith(".ck2", StringComparison.OrdinalIgnoreCase))
                        continue;
                    if (chosen != null)
                    {
                        problem = "ZIP has more than one .ck2 payload entry";
                        return false;
                    }
                    chosen = candidate;
                }
            }
            if (chosen is null)
            {
                problem = "ZIP has no payload entry";
                return false;
            }
            entry = chosen;
            return true;
        }

        private static long PayloadOffset(FileStream file, ZipEntry entry)
        {
            var header = new byte[30];
            if (ReadAt(file, entry.LocalHeaderOffset, header, 30) != 30)
                throw new InvalidDataException("the ZIP local header is truncated");
            if (BinaryPrimitives.ReadUInt32LittleEndian(header.AsSpan(0, 4)) != 0x04034b50)
                throw new InvalidDataException("the ZIP local header signature is wrong");
            int nameLength = BinaryPrimitives.ReadUInt16LittleEndian(header.AsSpan(26, 2));
            int extraLength = BinaryPrimitives.ReadUInt16LittleEndian(header.AsSpan(28, 2));
            return entry.LocalHeaderOffset + 30 + nameLength + extraLength;
        }

        private static string? StoredTailChecksum(FileStream file, ZipEntry entry)
        {
            long dataOffset = PayloadOffset(file, entry);
            long available = Math.Min(entry.CompressedSize, entry.UncompressedSize);
            if (available <= 0)
                return null;
            int count = (int)Math.Min(64, available);
            var tail = new byte[count];
            int read = ReadAt(file, dataOffset + available - count, tail, count);
            return read > 0 && TryChecksumInTail(tail, read, out string checksum) ? checksum : null;
        }

        private static string? DeflatedTailChecksum(FileStream file, ZipEntry entry)
        {
            long dataOffset = PayloadOffset(file, entry);
            long dataEnd = dataOffset + entry.CompressedSize;
            if (dataEnd > file.Length)
                throw new InvalidDataException("the ZIP payload runs past the end of the file");
            using var limited = new LimitedReadStream(file, dataOffset, entry.CompressedSize);
            using var deflate = new DeflateStream(limited, CompressionMode.Decompress);
            var buffer = new byte[64 * 1024];
            var tail = new byte[64];
            int tailLength = 0;
            while (true)
            {
                int read = deflate.Read(buffer, 0, buffer.Length);
                if (read <= 0)
                    break;
                AppendTail(tail, ref tailLength, buffer, read);
            }
            return tailLength > 0 && TryChecksumInTail(tail, tailLength, out string checksum) ? checksum : null;
        }

        private static void AppendTail(byte[] tail, ref int tailLength, byte[] chunk, int count)
        {
            if (count >= tail.Length)
            {
                Array.Copy(chunk, count - tail.Length, tail, 0, tail.Length);
                tailLength = tail.Length;
                return;
            }
            int keep = Math.Min(tailLength, tail.Length - count);
            if (keep > 0)
                Array.Copy(tail, tailLength - keep, tail, 0, keep);
            Array.Copy(chunk, 0, tail, keep, count);
            tailLength = keep + count;
        }

        private sealed class LimitedReadStream : Stream
        {
            private readonly FileStream _inner;
            private readonly long _length;
            private readonly long _end;
            private long _position;

            internal LimitedReadStream(FileStream inner, long start, long length)
            {
                _inner = inner;
                _position = start;
                _end = start + length;
                _length = length;
                _inner.Seek(start, SeekOrigin.Begin);
            }

            public override bool CanRead => true;

            public override bool CanSeek => false;

            public override bool CanWrite => false;

            public override long Length => _length;

            public override long Position
            {
                get => _position;
                set => throw new NotSupportedException();
            }

            public override int Read(byte[] buffer, int offset, int count)
            {
                long remaining = _end - _position;
                if (remaining <= 0)
                    return 0;
                if (count > remaining)
                    count = (int)remaining;
                int read = _inner.Read(buffer, offset, count);
                if (read > 0)
                    _position += read;
                return read;
            }

            public override int Read(Span<byte> buffer)
            {
                long remaining = _end - _position;
                if (remaining <= 0)
                    return 0;
                if (buffer.Length > remaining)
                    buffer = buffer.Slice(0, (int)remaining);
                int read = _inner.Read(buffer);
                if (read > 0)
                    _position += read;
                return read;
            }

            public override void Flush()
            {
            }

            public override long Seek(long offset, SeekOrigin origin) => throw new NotSupportedException();

            public override void SetLength(long value) => throw new NotSupportedException();

            public override void Write(byte[] buffer, int offset, int count) => throw new NotSupportedException();

            protected override void Dispose(bool disposing)
            {
                // The owner closes the file; this view only bounds the DeflateStream's reads.
                base.Dispose(disposing);
            }
        }
    }
}
