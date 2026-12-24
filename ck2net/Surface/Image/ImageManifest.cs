using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text.Json;

namespace Ck2Net.Surface;

/// <summary>image.json: what the capture was, and where in the process its objects were.</summary>
internal sealed class ImageManifest
{
    private ImageManifest(string directory)
    {
        Directory = directory;
    }

    internal string Directory { get; }

    internal string WorldKey { get; private init; } = string.Empty;

    internal long ModuleBase { get; private init; }

    internal long ModuleSize { get; private init; }

    internal long WorldPointer { get; private init; }

    /// <summary>The address of the empty-title cell (DAT_141667510) when the capture wrote process.empty_title.cell, or null for an older manifest.</summary>
    internal long? EmptyTitleCell { get; private init; }

    internal long CharactersBegin { get; private init; }

    internal long CharactersEnd { get; private init; }

    internal long ProvincesBegin { get; private init; }

    internal long ProvincesEnd { get; private init; }

    internal long ReligionsBegin { get; private init; }

    internal long ReligionsEnd { get; private init; }

    internal long CulturesGroupsBegin { get; private init; }

    internal long CulturesGroupsEnd { get; private init; }

    /// <summary>The title pool object, its block array and count, and its entry array and count.</summary>
    internal long TitlePool { get; private init; }

    internal long TitleBlocks { get; private init; }

    internal long TitleBlockCount { get; private init; }

    internal long TitleEntries { get; private init; }

    internal long TitleCount { get; private init; }

    /// <summary>sha256 of the manifest's own identity block, as the file writes it (canonical JSON).</summary>
    internal string IdentitySha256 { get; private init; } = string.Empty;

    internal string DumpFile { get; private init; } = string.Empty;

    internal long DumpBytes { get; private init; }

    internal long DumpMilliseconds { get; private init; }

    internal string BuildSha256 { get; private init; } = string.Empty;

    internal long BuildSize { get; private init; }

    internal string SaveSha256 { get; private init; } = string.Empty;

    internal string WorldFingerprint { get; private init; } = string.Empty;

    internal long WorldCharacters { get; private init; }

    internal long WorldProvinces { get; private init; }

    internal long WorldTitles { get; private init; }

    internal long WorldDateDays { get; private init; }

    internal string WorldKind { get; private init; } = string.Empty;

    internal string SaveName { get; private init; } = string.Empty;

    internal string Ck2alBin { get; private init; } = string.Empty;

    internal string Ck2alSha256 { get; private init; } = string.Empty;

    internal long Runtime { get; private init; }

    internal long Ck2seVersion { get; private init; }

    internal string Ck2seModuleSha256 { get; private init; } = string.Empty;

    internal string ModsFingerprint { get; private init; } = string.Empty;

    internal string DlcSha256 { get; private init; } = string.Empty;

    internal string CorpusHeaderSha256 { get; private init; } = string.Empty;

    /// <summary>The dump this manifest names, beside it.</summary>
    internal string DumpPath => Path.Combine(Directory, DumpFile);

    /// <summary>Every address the manifest points the reader at, named, for the containment check.</summary>
    internal IEnumerable<(string Name, long Address, int Length)> NamedAddresses()
    {
        yield return ("process.world_pointer", WorldPointer, 8);
        if (EmptyTitleCell is long emptyTitleCell)
            yield return ("process.empty_title.cell", emptyTitleCell, 8);
        yield return ("registries.characters", CharactersBegin, (int)(CharactersEnd - CharactersBegin));
        yield return ("registries.provinces", ProvincesBegin, (int)(ProvincesEnd - ProvincesBegin));
        yield return ("registries.religions", ReligionsBegin, (int)(ReligionsEnd - ReligionsBegin));
        yield return ("registries.cultures.groups", CulturesGroupsBegin, (int)(CulturesGroupsEnd - CulturesGroupsBegin));
    }

    internal static ImageManifest Load(string directory)
    {
        string path = Path.Combine(directory, "image.json");
        if (!File.Exists(path))
            throw new ImageException($"there is no image manifest at {path}");

        ImageManifest manifest;
        try
        {
            using JsonDocument document = JsonDocument.Parse(File.ReadAllText(path));
            JsonElement root = document.RootElement;
            JsonElement identity = root.GetProperty("identity");
            JsonElement build = identity.GetProperty("build");
            JsonElement process = root.GetProperty("process");
            JsonElement registries = root.GetProperty("registries");
            JsonElement characters = registries.GetProperty("characters");
            JsonElement provinces = registries.GetProperty("provinces");
            JsonElement religions = registries.GetProperty("religions");
            JsonElement cultures = registries.GetProperty("cultures");
            JsonElement titlePool = registries.GetProperty("title_pool");
            JsonElement dump = root.GetProperty("dump");

            long? emptyTitleCell = null;
            if (process.TryGetProperty("empty_title", out JsonElement emptyTitle) &&
                emptyTitle.ValueKind == JsonValueKind.Object &&
                emptyTitle.TryGetProperty("cell", out JsonElement emptyCell) &&
                emptyCell.ValueKind == JsonValueKind.String)
            {
                emptyTitleCell = Hex(emptyTitle, "cell");
            }

            manifest = new ImageManifest(directory)
            {
                WorldKey = Text(root, "world_key"),
                IdentitySha256 = Convert.ToHexStringLower(SHA256.HashData(
                    System.Text.Encoding.UTF8.GetBytes(identity.GetRawText()))),
                CorpusHeaderSha256 = Text(root, "corpus_header_sha256"),
                ModuleBase = Hex(process, "module_base"),
                ModuleSize = Number(process, "module_size"),
                WorldPointer = Hex(process, "world_pointer"),
                EmptyTitleCell = emptyTitleCell,
                CharactersBegin = Hex(characters, "begin"),
                CharactersEnd = Hex(characters, "end"),
                ProvincesBegin = Hex(provinces, "begin"),
                ProvincesEnd = Hex(provinces, "end"),
                ReligionsBegin = Hex(religions, "begin"),
                ReligionsEnd = Hex(religions, "end"),
                CulturesGroupsBegin = Hex(cultures, "groups_begin"),
                CulturesGroupsEnd = Hex(cultures, "groups_end"),
                TitlePool = Hex(titlePool, "pool"),
                TitleBlocks = Hex(titlePool, "blocks"),
                TitleBlockCount = Number(titlePool, "block_count"),
                TitleEntries = Hex(titlePool, "entries"),
                TitleCount = Number(titlePool, "count"),
                DumpFile = Text(dump, "file"),
                DumpBytes = Number(dump, "bytes"),
                DumpMilliseconds = Number(dump, "milliseconds"),
                BuildSha256 = Text(build, "sha256"),
                BuildSize = Number(build, "size"),
                SaveSha256 = identity.TryGetProperty("save", out JsonElement save) ? Text(save, "sha256") : string.Empty,
                SaveName = identity.TryGetProperty("save", out JsonElement saveName) ? Text(saveName, "name") : string.Empty,
                WorldFingerprint = Text(identity.GetProperty("world"), "fingerprint"),
                WorldKind = Text(identity.GetProperty("world"), "kind"),
                WorldDateDays = Number(identity.GetProperty("world"), "date_days"),
                WorldCharacters = Number(identity.GetProperty("world"), "characters"),
                WorldProvinces = Number(identity.GetProperty("world"), "provinces"),
                WorldTitles = Number(identity.GetProperty("world"), "titles"),
                Runtime = Number(identity, "runtime"),
                Ck2alBin = Text(identity.GetProperty("ck2al"), "bin"),
                Ck2alSha256 = Text(identity.GetProperty("ck2al"), "sha256"),
                Ck2seVersion = Number(identity.GetProperty("ck2se"), "version"),
                Ck2seModuleSha256 = Text(identity.GetProperty("ck2se"), "module_sha256"),
                ModsFingerprint = Text(identity.GetProperty("mods"), "fingerprint"),
                DlcSha256 = Text(identity.GetProperty("dlc"), "sha256"),
            };
        }
        catch (JsonException error)
        {
            throw new ImageException($"the image manifest is not the manifest schema: {error.Message}");
        }
        catch (KeyNotFoundException error)
        {
            throw new ImageException($"the image manifest is missing {error.Message}");
        }
        catch (InvalidOperationException error)
        {
            throw new ImageException($"the image manifest has a field of the wrong type: {error.Message}");
        }

        return manifest;
    }

    private static string Text(JsonElement parent, string name) =>
        parent.GetProperty(name).GetString() ?? throw new ImageException($"image.json: '{name}' is not a string");

    private static long Number(JsonElement parent, string name) =>
        parent.GetProperty(name).GetInt64();

    private static long Hex(JsonElement parent, string name)
    {
        string text = Text(parent, name);
        if (text.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
            text = text[2..];
        if (!long.TryParse(text, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out long value))
            throw new ImageException($"image.json: '{name}' is not a hex address: {parent.GetProperty(name)}");
        return value;
    }

    /// <summary>The manifest against the dump and against itself: the module base and size the dump records for CK2game.exe, the dump's own size, the world key derived from the save hash.</summary>
    internal string? Check(ImageFile image, long fileLength)
    {
        if (DumpBytes != fileLength)
            return $"image.json says image.dmp is {DumpBytes} bytes, the file on disk is {fileLength}";

        if (image.Bytes != DumpBytes)
            return $"the dump index covers {image.Bytes} bytes, image.json says {DumpBytes}";

        ImageFile.Module? gameModule = ModuleAt(image, "CK2game.exe");
        if (gameModule is null)
        {
            string names = string.Join(", ", image.Modules.Select(module => Path.GetFileName(module.Name)).Take(6));
            return "the dump records no CK2game.exe module (it names " + names + ", ...)";
        }
        ImageFile.Module game = gameModule.Value;
        if (game.Base != ModuleBase)
        {
            return $"image.json says CK2game.exe is at 0x{ModuleBase:x}, the dump records it at 0x{game.Base:x}";
        }
        if (game.Size != ModuleSize)
            return $"image.json says CK2game.exe is {ModuleSize} bytes, the dump records {game.Size}";

        string expectedKey = "save-" + (SaveSha256.Length >= 12 ? SaveSha256[..12] : SaveSha256);
        if (!string.Equals(WorldKey, expectedKey, StringComparison.Ordinal))
            return $"image.json's world_key '{WorldKey}' does not name its own save hash ({expectedKey})";

        if (TitleBlockCount <= 0 || TitleCount <= 0 || TitleCount > TitleBlockCount * 0x400)
        {
            return $"image.json names {TitleCount} title slots in {TitleBlockCount} blocks " +
                $"(at most {TitleBlockCount * 0x400})";
        }

        if (Span(CharactersBegin, CharactersEnd) is not long characters || characters != WorldCharacters)
            return $"the character registry 0x{CharactersBegin:x}-0x{CharactersEnd:x} is not {WorldCharacters} pointers";
        if (Span(ProvincesBegin, ProvincesEnd) is not long provinces || provinces != WorldProvinces + 1)
        {
            return $"the province registry 0x{ProvincesBegin:x}-0x{ProvincesEnd:x} is not {WorldProvinces + 1} " +
                "slots (province id 0 has a slot and is not a province)";
        }

        foreach ((string name, long address, int length) in NamedAddresses())
        {
            if (!image.TryMap(address, length, out _, out _, out string refusal))
                return $"{name} ({refusal})";
        }

        return null;
    }

    /// <summary>How many 8-byte pointers a registry span holds, or null when it is not a span.</summary>
    private static long? Span(long begin, long end) =>
        end <= begin || (end - begin) % 8 != 0 ? null : (end - begin) / 8;

    private static ImageFile.Module? ModuleAt(ImageFile image, string fileName)
    {
        foreach (ImageFile.Module module in image.Modules)
        {
            if (string.Equals(Path.GetFileName(module.Name), fileName, StringComparison.OrdinalIgnoreCase))
                return module;
        }
        return null;
    }
}
