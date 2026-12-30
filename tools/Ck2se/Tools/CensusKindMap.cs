using System;
using System.Collections.Generic;
using System.Linq;

namespace Ck2se.Tools;

/// <summary>One bases.csv row's census kind assignment and whether it owns that kind's census field rows.</summary>
public readonly struct CensusKindRow
{
    public CensusKindRow(string where, string entity, string contentKind, string censusFields)
    {
        Where = where;
        Entity = entity;
        ContentKind = contentKind;
        CensusFields = censusFields;
    }

    public string Where { get; }
    public string Entity { get; }
    public string ContentKind { get; }
    public string CensusFields { get; }
}

/// <summary>
/// Resolves each census content_kind to the one base whose members the census content-fields rows describe.
/// A content_kind may be shared by several bases (culture_group and culture both belong to 'cultures');
/// when it is, the described base is the one carrying census_fields=yes.
/// </summary>
public static class CensusKindMap
{
    public const string OwnerColumn = "census_fields";

    public static Dictionary<string, string> Owners(IEnumerable<CensusKindRow> rows, Action<string> fail)
    {
        var byKind = new Dictionary<string, List<CensusKindRow>>(StringComparer.Ordinal);
        var kindOrder = new List<string>();
        foreach (CensusKindRow row in rows)
        {
            if (row.CensusFields != "" && row.CensusFields != "yes")
            {
                fail(row.Where + ": census_fields '" + row.CensusFields + "' is not yes or empty");
            }

            if (row.ContentKind == "")
            {
                if (row.CensusFields == "yes")
                {
                    fail(row.Where + ": census_fields is set with no content_kind");
                }

                continue;
            }

            if (!byKind.TryGetValue(row.ContentKind, out List<CensusKindRow>? group))
            {
                group = new List<CensusKindRow>();
                byKind[row.ContentKind] = group;
                kindOrder.Add(row.ContentKind);
            }

            group.Add(row);
        }

        var owners = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (string kind in kindOrder)
        {
            List<CensusKindRow> group = byKind[kind];
            List<CensusKindRow> marked = group.Where(row => row.CensusFields == "yes").ToList();
            if (marked.Count > 1)
            {
                fail("bases.csv: content_kind '" + kind + "' has more than one census_fields=yes row (" +
                     string.Join(", ", marked.Select(row => row.Entity)) + ")");
            }

            if (marked.Count == 0 && group.Count > 1)
            {
                fail("bases.csv: content_kind '" + kind + "' is shared by " +
                     string.Join(", ", group.Select(row => row.Entity)) +
                     "; mark the census-described base with census_fields=yes");
            }

            CensusKindRow owner = marked.Count == 1 ? marked[0] : group[0];
            owners[kind] = owner.Entity;
        }

        return owners;
    }
}
