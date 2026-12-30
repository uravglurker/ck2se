using System;
using System.Collections.Generic;
using Ck2se.Tools;

namespace Ck2se.ToolsTests;

internal static class CensusKindMapTests
{
    private static Dictionary<string, string> Owners(Action<string> fail, params CensusKindRow[] rows)
    {
        return CensusKindMap.Owners(rows, fail);
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("census kind map: a unique content_kind owns its base without a marker", () =>
        {
            var rows = new[]
            {
                new CensusKindRow("bases.csv row 2", "building", "buildings", ""),
                new CensusKindRow("bases.csv row 3", "character", "", ""),
            };
            Dictionary<string, string> owners = Owners(message => throw new Exception(message), rows);
            Check.Equal(1, owners.Count);
            Check.Equal("building", owners["buildings"]);
        });

        runner.Add("census kind map: a shared content_kind uses the census_fields=yes base", () =>
        {
            var rows = new[]
            {
                new CensusKindRow("bases.csv row 2", "culture_group", "cultures", "yes"),
                new CensusKindRow("bases.csv row 3", "culture", "cultures", ""),
            };
            Dictionary<string, string> owners = Owners(message => throw new Exception(message), rows);
            Check.Equal("culture_group", owners["cultures"]);
        });

        runner.Add("census kind map: a shared content_kind with no owner or two owners is refused", () =>
        {
            var noOwner = new[]
            {
                new CensusKindRow("bases.csv row 2", "culture_group", "cultures", ""),
                new CensusKindRow("bases.csv row 3", "culture", "cultures", ""),
            };
            Check.ThrowsMatch(() => Owners(message => throw new ToolException(message), noOwner),
                @"content_kind 'cultures' is shared by culture_group, culture; mark the census-described base with census_fields=yes");

            var twoOwners = new[]
            {
                new CensusKindRow("bases.csv row 2", "culture_group", "cultures", "yes"),
                new CensusKindRow("bases.csv row 3", "culture", "cultures", "yes"),
            };
            Check.ThrowsMatch(() => Owners(message => throw new ToolException(message), twoOwners),
                @"content_kind 'cultures' has more than one census_fields=yes row \(culture_group, culture\)");
        });

        runner.Add("census kind map: the census_fields value is yes or empty and needs a content_kind", () =>
        {
            Check.ThrowsMatch(
                () => Owners(message => throw new ToolException(message),
                    new CensusKindRow("bases.csv row 2", "culture", "cultures", "true")),
                "census_fields 'true' is not yes or empty");
            Check.ThrowsMatch(
                () => Owners(message => throw new ToolException(message),
                    new CensusKindRow("bases.csv row 2", "culture", "", "yes")),
                "census_fields is set with no content_kind");
        });
    }
}
