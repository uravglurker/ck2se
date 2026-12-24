using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace Ck2Net.Surface;

/// <summary>The definition kinds the offline pass reads beside the five registries: a content definition is a heap object built at content load.</summary>
internal sealed class DefinitionKind
{
    internal const string ExpectedBuildSha256 =
        "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";

    internal const string ExpectedCk2alSha256 =
        "5027da757a3eb9630755d9901039dea9898243012af3362a17f68411dc438328";

    /// <summary>Why this manifest's definition read must not run, or null when build and CK2AL are the pair the RVAs were read against.</summary>
    internal static string? IdentityRefusal(string buildSha256, string ck2alSha256)
    {
        if (!string.Equals(buildSha256, ExpectedBuildSha256, StringComparison.OrdinalIgnoreCase))
        {
            return "the manifest's build sha256 " + Short(buildSha256) +
                " is not the 3.3.3 build this host resolves (" + Short(ExpectedBuildSha256) +
                "); the definition RVAs are pinned to it";
        }
        if (!string.Equals(ck2alSha256, ExpectedCk2alSha256, StringComparison.OrdinalIgnoreCase))
        {
            return "the manifest's CK2AL sha256 " + Short(ck2alSha256) +
                " is not the dist this host resolves (" + Short(ExpectedCk2alSha256) + ")";
        }
        return null;
    }

    private static string Short(string sha256) =>
        sha256.Length >= 12 ? sha256[..12] : sha256.Length == 0 ? "(none)" : sha256;

    internal DefinitionKind(string kind, string baseName, char code, long globalId, string symbol,
        int managerOffset, int beginOffset, int endOffset, int nameOffset, int ordinalOffset,
        string witness, long anchorOffset = 0)
    {
        Kind = kind;
        Base = baseName;
        Code = code;
        GlobalId = globalId;
        Symbol = symbol;
        AnchorOffset = anchorOffset;
        ManagerOffset = managerOffset;
        BeginOffset = beginOffset;
        EndOffset = endOffset;
        NameOffset = nameOffset;
        OrdinalOffset = ordinalOffset;
        Witness = witness;
    }

    /// <summary>The kind's name in the run file and the report.</summary>
    internal string Kind { get; }

    /// <summary>The Base whose member rows the kind is read against.</summary>
    internal string Base { get; }

    /// <summary>The one-character cell code, distinct from the five registries' c/p/t/r/u.</summary>
    internal char Code { get; }

    /// <summary>The CK2AL data id of the module global, resolved to its RVA by Anchor.</summary>
    internal long GlobalId { get; }

    /// <summary>The decompiled global's name, for a refusal that names what it could not read.</summary>
    internal string Symbol { get; }

    /// <summary>A deliberate offset from the resolved global, for the harness's wrong-anchor case.</summary>
    internal long AnchorOffset { get; }

    /// <summary>The registry's offset inside the manager object, or 0 when the global is the registry.</summary>
    internal int ManagerOffset { get; }

    /// <summary>The iteration vector's begin and end, relative to the registry struct.</summary>
    internal int BeginOffset { get; }

    internal int EndOffset { get; }

    /// <summary>The definition's name std::string, relative to the object.</summary>
    internal int NameOffset { get; }

    /// <summary>The object's ordinal field, or -1 when the kind has no ordinal.</summary>
    internal int OrdinalOffset { get; }

    /// <summary>True when the save writes this kind's ordinal and not its name (trait).</summary>
    internal bool WitnessByOrdinal => Kind == "trait";

    /// <summary>How the save writes a reference to this kind, for the per-kind line.</summary>
    internal string Witness { get; }

    /// <summary>The global's address in the captured process: moduleBase + the CK2AL id's RVA, plus the harness's deliberate offset. 0 when the id is not in this build's table.</summary>
    internal long Anchor(long moduleBase) =>
        Ck2alIds.TryRva(GlobalId, out long rva) ? moduleBase + rva + AnchorOffset : 0;

    /// <summary>The kinds whose registry and name the image can resolve, and whose names (or ordinals) the save writes.</summary>
    internal static readonly DefinitionKind[] All =
    {
        new("building", "Building", 'b', BuildingRegistryId, "DAT_14176B730",
            0, 0x10, 0x18, 0x368, 0x460, "save: <name>=yes in a holding"),

        new("law", "Law", 'l', DecisionManagerId, "DAT_14176DAD8",
            0x218, 0x10, 0x18, 0x368, -1, "save: law=\"<name>\""),

        new("trait", "Trait", 'i', TraitRegistryId, "DAT_141667540",
            0, 0x10, 0x18, 0x368, 0xe8c, "save: tr={ <ordinal> } (ordinals, not names)"),

        new("government", "Government", 'g', DecisionManagerId, "DAT_14176DAD8",
            0x240, 0x10, 0x18, 0x368, -1, "save: gov=<name>"),

        new("religion_modifier", "ReligionModifier", 'm', OpinionManagerId, "DAT_141667390",
            0x268, 0x10, 0x18, 0x10, -1, "save: authority={ modifier=\"<name>\" }"),
    };

    internal const long OpinionManagerId = 202264;
    internal const long TraitRegistryId = 202265;
    internal const long BuildingRegistryId = 202266;
    internal const long DecisionManagerId = 202267;
}

/// <summary>The save's own references to the definition kinds, read from the committed parse ck2net/data/definition-references-2026-12-02.csv.</summary>
internal sealed class DefinitionReferences
{
    private const string FilePath = "ck2net/data/definition-references-2026-12-02.csv";

    private readonly Dictionary<string, List<(string Identity, long Count, int Line)>> _byKind =
        new(StringComparer.Ordinal);

    private DefinitionReferences()
    {
    }

    internal string Source { get; private set; } = string.Empty;

    /// <summary>The references for one kind, or an empty list when the file is absent or has none.</summary>
    internal IReadOnlyList<(string Identity, long Count, int Line)> Of(string kind) =>
        _byKind.TryGetValue(kind, out List<(string Identity, long Count, int Line)>? rows)
            ? rows
            : Array.Empty<(string Identity, long Count, int Line)>();

    /// <summary>The committed parse, when it is on this machine; otherwise one named absence and no comparison, so a run without the save still reads every definition.</summary>
    internal static DefinitionReferences Open()
    {
        var references = new DefinitionReferences();
        string path = System.IO.Path.Combine(ImagePaths.RepoRoot(), FilePath);
        if (!File.Exists(path))
        {
            references.Source = "no save reference file at " + FilePath;
            return references;
        }

        List<string[]> rows = MembersTable.ParseCsv(File.ReadAllText(path, Encoding.UTF8));
        if (rows.Count == 0)
        {
            references.Source = FilePath + " is empty";
            return references;
        }

        string[] header = rows[0];
        int kindColumn = Array.IndexOf(header, "kind");
        int identityColumn = Array.IndexOf(header, "identity");
        int countColumn = Array.IndexOf(header, "references");
        int lineColumn = Array.IndexOf(header, "first_line");
        if (kindColumn < 0 || identityColumn < 0 || countColumn < 0)
        {
            references.Source = FilePath + " has no kind/identity/references column";
            return references;
        }

        for (int index = 1; index < rows.Count; ++index)
        {
            string[] row = rows[index];
            if (row.Length <= kindColumn || row.Length <= identityColumn ||
                row.Length <= countColumn || row[kindColumn].Length == 0)
                continue;
            if (!long.TryParse(row[countColumn], NumberStyles.Integer, CultureInfo.InvariantCulture, out long count))
                continue;
            int line = lineColumn >= 0 && row.Length > lineColumn &&
                int.TryParse(row[lineColumn], NumberStyles.Integer, CultureInfo.InvariantCulture, out int parsed)
                ? parsed
                : 0;
            if (!references._byKind.TryGetValue(row[kindColumn], out List<(string Identity, long Count, int Line)>? list))
            {
                list = new List<(string Identity, long Count, int Line)>();
                references._byKind[row[kindColumn]] = list;
            }
            list.Add((row[identityColumn], count, line));
        }

        references.Source = FilePath + " (" + references._byKind.Count + " kind(s))";
        return references;
    }
}
