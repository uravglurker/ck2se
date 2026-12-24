using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using System.Text.Json.Nodes;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal sealed partial class ImageRunner
{
    private void WriteCell(TextWriter writer, char kind, Entity entity, MembersTable.Row row, int code,
        long value, long address)
    {
        string range = "-";
        if ((code == 1 || code == 0) && address != 0 &&
            _image.TryMap(address, 1, out ImageFile.Range holder, out _, out _))
        {
            range = Hex(holder.Start);
        }

        var line = new StringBuilder(64);
        line.Append(kind).Append(',')
            .Append(entity.Ord.ToString(CultureInfo.InvariantCulture)).Append(',')
            .Append(entity.Id.ToString(CultureInfo.InvariantCulture)).Append(',')
            .Append(row.Member.ToString(CultureInfo.InvariantCulture)).Append(',')
            .Append(code.ToString(CultureInfo.InvariantCulture)).Append(',')
            .Append(code == 1 ? value.ToString(CultureInfo.InvariantCulture) : "-").Append(',')
            .Append(code == 1 || code == 0 ? Hex(address) : "-").Append(',')
            .Append(range);
        writer.Write(line.ToString());
        writer.Write('\n');
    }

    private static void WriteTotals(TextWriter writer, RunResult result)
    {
        foreach (KindResult kind in result.Kinds)
        {
            writer.Write("# kind " + kind.Kind + " entities=" + kind.Entities + " rows=" + kind.BaseRows +
                " hand=" + kind.HandRows + " hand-unavailable=" + kind.HandUnavailable +
                " cells=" + kind.Cells + " values=" + kind.Values + " zeros=" + kind.Zeros +
                " empty=" + kind.Empty + " refused=" + kind.Refusals + " faults=" + kind.Faults +
                (kind.Refused is null ? string.Empty : " registry-refused=" + kind.Refused) + "\n");

            if (kind.RankHistogram is not null)
            {
                var line = new StringBuilder("# rank " + kind.Kind);
                for (int rank = 0; rank < kind.RankHistogram.Length; ++rank)
                    line.Append(' ').Append(rank).Append(':').Append(kind.RankHistogram[rank]);
                line.Append(" outside:").Append(kind.RankOutOfRange);
                if (kind.RankSuspect is not null)
                    line.Append(" note=").Append(kind.RankSuspect);
                writer.Write(line.Append('\n').ToString());
            }

            if (kind.CensusNote is not null || kind.CensusIdsEqual + kind.CensusIdsDivergent +
                kind.CensusNamesEqual + kind.CensusNamesNull + kind.CensusNamesDivergent > 0)
            {
                writer.Write("# census " + kind.Kind + " ids=" + (kind.CensusIdSource ?? "-") +
                    " ids-equal=" + kind.CensusIdsEqual +
                    " ids-divergent=" + kind.CensusIdsDivergent +
                    " names-equal=" + kind.CensusNamesEqual + " names-null=" + kind.CensusNamesNull +
                    " names-divergent=" + kind.CensusNamesDivergent +
                    (kind.CensusNote is null ? string.Empty : " note=" + kind.CensusNote) + "\n");
            }

            if (kind.Definition is not null && result.DefinitionRefusal is null)
            {
                writer.Write("# definition " + kind.Kind +
                    " definitions=" + kind.Entities +
                    " rows=" + kind.BaseRows +
                    " cells=" + kind.Cells +
                    " refused=" + kind.Refusals +
                    " faults=" + kind.Faults +
                    " names=" + kind.NamesRead +
                    " distinct=" + kind.DefinitionNames.Count +
                    " name-empty=" + kind.NamesEmpty +
                    " name-refused=" + kind.NamesRefused +
                    (kind.Definition!.WitnessByOrdinal ? " ordinals=" + kind.DefinitionOrdinals.Count : string.Empty) +
                    " witness=" + (kind.WitnessSource ?? "-") +
                    " referenced=" + kind.WitnessReferenced +
                    " matched=" + kind.WitnessMatched +
                    " divergent=" + kind.WitnessDivergent +
                    " unreferenced=" + kind.WitnessUnreferenced + "\n");
                if (kind.DefinitionShape is not null)
                    writer.Write("# shape " + kind.Kind + " " + kind.DefinitionShape + "\n");
                foreach (string example in kind.WitnessExamples)
                    writer.Write("# witness " + kind.Kind + " " + example + "\n");
            }
        }

        writer.Write("# total entities=" + result.EntityCount + " cells=" + result.Cells + " values=" +
            result.Values + " zeros=" + result.Zeros + " empty=" + result.Empty + " refused=" +
            result.Refusals + " faults=" + result.Faults +
            " hand-unavailable=" + result.HandUnavailable + "\n");
    }

    /// <summary>The committed census of this capture, as the second witness of the pass: the fixture is tied to the capture by its world fingerprint, not by its placeholder save identity.</summary>
    private void CompareCensus(RunResult result)
    {
        string folder = Path.Combine(ImagePaths.RepoRoot(), ImagePaths.CommittedCorpusDirectory);
        if (!File.Exists(Path.Combine(folder, "header.json")))
        {
            foreach (KindResult kind in result.Kinds)
                kind.CensusNote = "no corpus at " + folder;
            return;
        }

        Corpus corpus;
        try
        {
            corpus = CorpusLoader.Read(folder);
        }
        catch (CorpusException error)
        {
            foreach (KindResult kind in result.Kinds)
                kind.CensusNote = "the corpus does not read: " + error.Message;
            return;
        }

        string fingerprint = CorpusLoader.Text(corpus.Header["world"] as JsonObject ?? new(), "fingerprint") ?? string.Empty;
        if (!string.Equals(fingerprint, _manifest.WorldFingerprint, StringComparison.Ordinal))
        {
            foreach (KindResult kind in result.Kinds)
                kind.CensusNote = "the corpus world " + (fingerprint.Length >= 12 ? fingerprint[..12] : fingerprint) +
                    " is not the capture's " + (_manifest.WorldFingerprint.Length >= 12 ? _manifest.WorldFingerprint[..12] : _manifest.WorldFingerprint);
            return;
        }

        foreach (KindResult kind in result.Kinds)
        {
            CorpusFile? file = null;
            foreach (CorpusFile candidate in corpus.Files)
            {
                if (candidate.Kind == kind.Kind && candidate.Present)
                    file = candidate;
            }
            if (file is null)
            {
                kind.CensusNote = "the corpus has no census-" + kind.Kind + ".jsonl";
                continue;
            }

            var rows = new Dictionary<long, CorpusRow>();
            foreach (CorpusRow row in file.Rows)
                rows[row.Ord] = row;

            bool censusHasId = false;
            foreach (CorpusRow row in file.Rows)
            {
                if (row.Id is not null)
                    censusHasId = true;
            }
            Dictionary<int, long> source = kind.IdRow is not null ? kind.IdAnswers : kind.Ids;
            kind.CensusIdSource = censusHasId ? kind.IdRow ?? "walk" : null;
            foreach (KeyValuePair<int, long> answered in source)
            {
                if (!rows.TryGetValue(answered.Key, out CorpusRow? row))
                {
                    kind.CensusIdsDivergent++;
                    continue;
                }
                if (row.Id is not long censusId)
                    continue;
                if (censusId == answered.Value)
                    kind.CensusIdsEqual++;
                else
                    kind.CensusIdsDivergent++;
            }

            foreach (KeyValuePair<int, (long Id, string? Name, int Code)> pair in kind.Names)
            {
                if (!rows.TryGetValue(pair.Key, out CorpusRow? row))
                {
                    kind.CensusNamesDivergent++;
                    continue;
                }
                if (row.Name is null)
                {
                    if (pair.Value.Code == 0)
                        kind.CensusNamesNull++;
                    else
                        kind.CensusNamesDivergent++;
                }
                else if (pair.Value.Code == 1 && string.Equals(row.Name, pair.Value.Name, StringComparison.Ordinal))
                {
                    kind.CensusNamesEqual++;
                }
                else
                {
                    kind.CensusNamesDivergent++;
                }
            }
        }
    }

    /// <summary>The save's own references against the definitions read from memory.</summary>
    private void CompareDefinitions(RunResult result)
    {
        var definitions = new List<KindResult>();
        foreach (KindResult kind in result.Kinds)
        {
            if (kind.Definition is not null)
                definitions.Add(kind);
        }
        if (definitions.Count == 0)
            return;
        if (result.DefinitionRefusal is not null)
            return;

        DefinitionReferences references = DefinitionReferences.Open();
        if (references.Source.StartsWith("no save", StringComparison.Ordinal) ||
            references.Source.EndsWith("is empty", StringComparison.Ordinal) ||
            references.Source.Contains("has no", StringComparison.Ordinal))
        {
            foreach (KindResult kind in definitions)
                kind.WitnessSource = references.Source;
            return;
        }

        foreach (KindResult kind in definitions)
        {
            DefinitionKind definition = kind.Definition!;
            kind.WitnessSource = references.Source;
            IReadOnlyList<(string Identity, long Count, int Line)> rows = references.Of(definition.Kind);
            if (definition.WitnessByOrdinal)
            {
                var referenced = new Dictionary<long, int>();
                foreach ((string identity, long _, int line) in rows)
                {
                    if (long.TryParse(identity, NumberStyles.Integer, CultureInfo.InvariantCulture, out long ordinal))
                        referenced[ordinal] = line;
                }
                long matched = 0;
                foreach (KeyValuePair<long, int> pair in referenced)
                {
                    if (kind.DefinitionOrdinals.Contains(pair.Key))
                    {
                        matched++;
                    }
                    else if (kind.WitnessExamples.Count < WitnessExamples)
                    {
                        kind.WitnessExamples.Add("save ordinal " + pair.Key + " has no definition (save:L" + pair.Value + ")");
                    }
                }
                kind.WitnessReferenced = referenced.Count;
                kind.WitnessMatched = matched;
                kind.WitnessDivergent = referenced.Count - matched;
                kind.WitnessUnreferenced = kind.Entities - matched;
                continue;
            }

            var prefixes = new HashSet<string>(StringComparer.Ordinal);
            foreach (string name in kind.DefinitionNames)
            {
                int underscore = name.IndexOf('_', StringComparison.Ordinal);
                if (underscore > 0)
                    prefixes.Add(name[..(underscore + 1)]);
            }

            var candidates = new List<(string Identity, long Count, int Line)>();
            foreach ((string identity, long count, int line) in rows)
            {
                if (definition.Kind == "building" && !HasPrefix(prefixes, identity))
                    continue;
                candidates.Add((identity, count, line));
            }

            var matchedNames = new HashSet<string>(StringComparer.Ordinal);
            foreach ((string identity, long _, int line) in candidates)
            {
                if (kind.DefinitionNames.Contains(identity))
                {
                    matchedNames.Add(identity);
                }
                else if (kind.WitnessExamples.Count < WitnessExamples)
                {
                    kind.WitnessExamples.Add("save name '" + identity + "' has no definition (save:L" + line + ")");
                }
            }
            kind.WitnessReferenced = candidates.Count;
            kind.WitnessMatched = matchedNames.Count;
            kind.WitnessDivergent = candidates.Count - matchedNames.Count;
            kind.WitnessUnreferenced = kind.Entities - matchedNames.Count;
        }
    }

    private const int WitnessExamples = 8;

    /// <summary>Whether a save key's leading prefix_ is one some definition of the kind uses.</summary>
    private static bool HasPrefix(HashSet<string> prefixes, string key)
    {
        int underscore = key.IndexOf('_', StringComparison.Ordinal);
        return underscore > 0 && prefixes.Contains(key[..(underscore + 1)]);
    }

    /// <summary>One kind's registry walk, or the named refusal that stopped it.</summary>
    private string? Walk(string kind, out List<Entity> entities)
    {
        entities = kind switch
        {
            KindCharacter => new List<Entity>(),
            KindProvince => new List<Entity>(),
            KindTitle => new List<Entity>(),
            KindReligion => new List<Entity>(),
            KindCulture => new List<Entity>(),
            _ => throw new ArgumentOutOfRangeException(nameof(kind)),
        };

        return kind switch
        {
            KindCharacter => WalkCharacters(entities),
            KindProvince => WalkProvinces(entities),
            KindTitle => WalkTitles(entities),
            KindReligion => WalkReligions(entities),
            KindCulture => WalkCultures(entities),
            _ => "unknown kind",
        };
    }

    /// <summary>The character vector at world+0x100: a span of CCharacter*, id at +0x14.</summary>
    private string? WalkCharacters(List<Entity> entities)
    {
        for (long slot = _manifest.CharactersBegin; slot < _manifest.CharactersEnd; slot += 8)
        {
            if (!_image.TryReadU64(slot, out ulong value, out string refusal))
                return "the character registry at " + Hex(slot) + " is unreadable: " + refusal;
            if (value == 0)
                continue;

            long character = (long)value;
            if (!_image.TryReadU32(character + 0x14, out uint id, out refusal))
                return "character id at " + Hex(character + 0x14) + " is unreadable: " + refusal;
            entities.Add(new Entity(entities.Count, id, (nint)character));
        }
        return null;
    }

    /// <summary>The province array at world+0x278, index = province id; slot 0 is not a province, so it is skipped and the ordinal is the id.</summary>
    private string? WalkProvinces(List<Entity> entities)
    {
        long slot = 0;
        for (long address = _manifest.ProvincesBegin; address < _manifest.ProvincesEnd; address += 8, ++slot)
        {
            if (!_image.TryReadU64(address, out ulong value, out string refusal))
                return "the province registry at " + Hex(address) + " is unreadable: " + refusal;
            if (slot == 0 || value == 0)
                continue;
            entities.Add(new Entity((int)slot, slot, (nint)(long)value));
        }
        return null;
    }

    /// <summary>The paged title pool: id -&gt; block = id &gt;&gt; 10, slot = id &amp; 0x3ff, record = blockBase + slot*0xd38.</summary>
    private string? WalkTitles(List<Entity> entities)
    {
        if (_manifest.TitleBlockCount <= 0 || _manifest.TitleCount <= 0)
            return "the manifest names no title pool blocks";

        for (long id = 0; id < _manifest.TitleCount; ++id)
        {
            long block = id >> 10;
            long slot = id & 0x3ff;
            if (block >= _manifest.TitleBlockCount)
            {
                return "title id " + id + " needs block " + block + " but the manifest names only " +
                    _manifest.TitleBlockCount + " blocks";
            }

            if (!_image.TryReadU64(_manifest.TitleBlocks + block * 8, out ulong blockBase, out string refusal))
                return "title block " + block + " is unreadable: " + refusal;
            if (blockBase == 0)
                continue; // a block the pool never allocated

            long record = (long)blockBase + slot * TitleSlotStride;
            if (!_image.TryReadU64(_manifest.TitleEntries + id * TitleEntryStride + TitleEntrySlot, out ulong owner,
                    out refusal))
                return "the title entry " + id + " is unreadable: " + refusal;
            if ((long)owner != record)
                continue; // a slot the pool does not own

            if (!_image.TryReadU32(record + TitleSlotMarker, out uint marker, out refusal))
                return "the title record " + id + " is unreadable: " + refusal;
            if (marker == TitleMarkerFree)
                continue;
            if ((marker & TitleIdMask) != id)
            {
                return "the title record at " + Hex(record) + " carries id " + (marker & TitleIdMask) +
                    ", the pool slot is " + id;
            }
            entities.Add(new Entity(entities.Count, id, (nint)record));
        }
        return null;
    }

    /// <summary>The religion vector at registry+0x28; the object's own ordinal is at +0x100.</summary>
    private string? WalkReligions(List<Entity> entities)
    {
        for (long address = _manifest.ReligionsBegin; address < _manifest.ReligionsEnd; address += 8)
        {
            if (!_image.TryReadU64(address, out ulong value, out string refusal))
                return "the religion registry at " + Hex(address) + " is unreadable: " + refusal;
            if (value == 0)
                continue;

            long religion = (long)value;
            if (!_image.TryReadU32(religion + ReligionIdOffset, out uint id, out refusal))
                return "the religion ordinal at " + Hex(religion + ReligionIdOffset) + " is unreadable: " + refusal;
            entities.Add(new Entity(entities.Count, id, (nint)religion));
        }
        return null;
    }

    /// <summary>The culture registry's groups (registry+0x10), each a linked list at group+0x10 with the object at +0 and the next node at +0x10.</summary>
    private string? WalkCultures(List<Entity> entities)
    {
        for (long address = _manifest.CulturesGroupsBegin; address < _manifest.CulturesGroupsEnd; address += 8)
        {
            if (!_image.TryReadU64(address, out ulong group, out string refusal))
                return "the culture group vector at " + Hex(address) + " is unreadable: " + refusal;
            if (group == 0)
                continue;

            if (!_image.TryReadU64((long)group + CultureGroupHeadOffset, out ulong node, out refusal))
                return "culture group " + Hex((long)group) + "'s list head is unreadable: " + refusal;

            while (node != 0)
            {
                if (entities.Count >= CapCulture)
                    return "the culture walk passed the " + CapCulture + " cap";

                if (!_image.TryReadU64((long)node, out ulong culture, out refusal))
                    return "culture node " + Hex((long)node) + " is unreadable: " + refusal;
                if (!_image.TryReadU64((long)node + CultureNodeNextOffset, out ulong next, out refusal))
                    return "culture node " + Hex((long)node) + "'s next is unreadable: " + refusal;
                if (culture == 0)
                    return "a culture node at " + Hex((long)node) + " names no object";

                entities.Add(new Entity(entities.Count, -1, (nint)(long)culture));
                node = next;
            }

        }
        return null;
    }

    internal static string Hex(long value) => "0x" + value.ToString("x", CultureInfo.InvariantCulture);
}
