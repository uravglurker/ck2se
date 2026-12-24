using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;

namespace Ck2Net.Surface;

/// <summary>CK2AL ids the image host needs, resolved through the generated id table (ck2al/gen/out, ck2al-manifest.csv) rather than compiled in.</summary>
internal static class Ck2alIds
{
    private static Dictionary<long, long>? _rvas;

    /// <summary>Why the table could not be read, or null when it loaded.</summary>
    internal static string? TableProblem { get; private set; }

    internal static long Rva(long id)
    {
        if (TryRva(id, out long rva))
            return rva;
        if (TableProblem is not null)
            throw new ImageException(TableProblem);
        throw new ImageException(
            $"CK2AL id {id} is not in the ck2al/gen/out ck2al-manifest.csv - the image host refuses " +
            "rather than compile a game address in");
    }

    /// <summary>The id's RVA, or false when the id or the table is absent.</summary>
    internal static bool TryRva(long id, out long rva)
    {
        rva = 0;
        try
        {
            Dictionary<long, long> rvas = _rvas ??= Load();
            return rvas.TryGetValue(id, out rva);
        }
        catch (ImageException error)
        {
            TableProblem = error.Message;
            return false;
        }
    }

    private static Dictionary<long, long> Load()
    {
        string path = Path.Combine(ImagePaths.RepoRoot(), "ck2al", "gen", "out", "ck2al-manifest.csv");
        if (!File.Exists(path))
        {
            throw new ImageException(
                "the CK2AL id table is missing at " + path +
                " - the image host refuses rather than compile a game address in");
        }

        List<string[]> rows = MembersTable.ParseCsv(File.ReadAllText(path, Encoding.UTF8));
        var map = new Dictionary<long, long>();
        for (int index = 1; index < rows.Count; index++)
        {
            string[] cells = rows[index];
            if (cells.Length < 3)
                continue;
            if (!long.TryParse(cells[0], NumberStyles.Integer, CultureInfo.InvariantCulture, out long id))
                continue;
            string rvaText = cells[2];
            if (!rvaText.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
                continue;
            if (long.TryParse(rvaText[2..], NumberStyles.HexNumber, CultureInfo.InvariantCulture, out long rva))
                map[id] = rva;
        }
        return map;
    }
}
