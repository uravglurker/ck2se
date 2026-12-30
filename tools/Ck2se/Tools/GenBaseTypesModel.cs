using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.Linq;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public sealed class TemplatePart
{
    public string Kind = "";
    public string Text = "";
    public string Key = "";
}

public sealed class EffectInfo
{
    public string Kind = "";
    public string Key = "";
}

public sealed class Member
{
    public BaseInfo Base = null!;
    public string Entity = "";
    public string BaseName = "";
    public string Name = "";
    public string Script = "";
    public string CsType = "";
    public string Default = "";
    public string Unit = "";
    public OpValue Get = new();
    public OpValue Set = new();
    public string Status = "";
    public long GetWitness;
    public long SetWitness;
    public string Locator = "";
    public string Exemption = "";
    public string SetReason = "";
    public ParsedPath? Path;
    public string PathText = "";
    public List<string> Source = new();
    public string Alias = "";
    public string TokenId = "";
    public bool Native;
    public string Access = "";
    public string Note = "";
    public long Line;
    public EffectInfo? Effect;
    public HashSet<string>? Enums;
    public HashSet<string>? BaseNames;
    public long Index;
}

public sealed class BaseInfo
{
    public string Entity = "";
    public string Base = "";
    public string Shape = "";
    public string ContentKind = "";
    public string Save = "";
    public string SaveEvidence = "";
    public string Status = "";
    public string Note = "";
    public string Locator = "";
    public string Identity = "";
    public string IdentityType = "";
    public string IdentityEvidence = "";
    public string LocTitle = "";
    public string LocDescription = "";
    public List<TemplatePart> LocTitleParts = new();
    public List<TemplatePart> LocDescriptionParts = new();
    public string LocEvidence = "";
    public string SurfaceNote = "";
    public long EntityId;
    public List<Member> Members = new();
    public List<Member> Hand = new();
    public int HandCount;
    public BaseInfo? Modifiers;
}

public sealed class EnumValue
{
    public string Member = "";
    public string Name = "";
    public long Value;
    public string Locator = "";
    public string Status = "";
}

public sealed class EnumGroup
{
    public string Name = "";
    public List<EnumValue> Values = new();
}

public sealed class ModifierProperty
{
    public string Key = "";
    public string Member = "";
    public long Slot;
    public long TokenId;
    public string ValueKind = "";
    public string Locator = "";
    public string Note = "";
}

public sealed class ModifierTable
{
    public Dictionary<string, BaseInfo> ByEntity = new(StringComparer.Ordinal);
    public List<ModifierProperty> Properties = new();
    public int KeysPerKind;
    public Dictionary<string, int> Counts = new(StringComparer.Ordinal);
}

public sealed class ExemptRow
{
    public string Entity = "";
    public string Script = "";
    public string Exemption = "";
    public long Line;
}

public sealed class CensusRow
{
    public CensusRow(string entity, string script)
    {
        Entity = entity;
        Script = script;
    }

    public string Entity { get; }
    public string Script { get; }
}

public sealed class CensusCoverageResult
{
    public int Keys;
    public List<string> Uncovered = new();
}

public sealed class NativeKeyShape
{
    public string Shape = "";
    public string Encoding = "";
    public string Script = "";
}

public sealed class FieldUnit
{
    public string Key = "";
    public string Unit = "";
    public long Line;
}

public sealed class FieldUnits
{
    public Dictionary<string, string> ByKey = new(StringComparer.Ordinal);
    public List<FieldUnit> Declared = new();
    public HashSet<string> Used = new(StringComparer.Ordinal);
}

public sealed class ParsedMembers
{
    public List<Member> Members = new();
    public int Exempt;
    public int Hand;
    public int Generated;
    public List<ExemptRow> ExemptRows = new();
}

internal sealed class ModifierKind
{
    public BaseInfo Base = null!;
    public Dictionary<string, Row> Keys = new(StringComparer.Ordinal);
    public List<string> KeyOrder = new();
}

public static class GenBaseTypesModel
{
    public static readonly int ModifierSlots = 191;

    private static readonly string[] ModifierColumns =
    {
        "entity", "base", "key", "member", "slot", "token_id", "value_kind", "cover", "locator", "note",
    };

    private static readonly HashSet<string> ModifierCovers = new(StringComparer.Ordinal) { "property", "string", "kind-field" };

    private static readonly HashSet<string> ModifierValueKinds = new(StringComparer.Ordinal) { "int", "percent" };

    private static readonly HashSet<string> FieldUnitNames = new(StringComparer.Ordinal) { "milli", "days", "q15" };

    private static readonly HashSet<string> EffectDeltaTypes = new(StringComparer.Ordinal)
    {
        "byte", "sbyte", "short", "ushort", "int", "uint",
    };

    private const string ScriptKeyPattern = "^[A-Za-z0-9_]+$";
    private const string AliasSynonymPattern = "^synonym:([A-Z][A-Za-z0-9_]*)$";
    private const string AliasOpenPattern = "^open:[a-z0-9][a-z0-9.-]*$";

    [DoesNotReturn]
    private static void Fail(string message)
    {
        throw new ToolException(message);
    }

    public static string ReadText(string path)
    {
        return ToolCommon.ReadText(path);
    }

    private sealed record UnitShape(string Cs, string Member, string Terminal, string Text);

    private static readonly Dictionary<string, UnitShape> Units = new(StringComparer.Ordinal)
    {
        ["milli"] = new("int", "double", "i32", "a 4-byte int store"),
        ["days"] = new("int", "int", "i32", "a 4-byte int store"),
        ["q15"] = new("long", "double", "i64", "an 8-byte int store"),
    };

    public static List<BaseInfo> ParseBases(string text, GenerationContext enumsContext)
    {
        List<Row> rows = GenBaseTypesRules.ParseCsv(text, "ck2net/gen/base/bases.csv");
        GenBaseTypesRules.RequireColumns(rows, GenBaseTypesRules.BaseColumns, "ck2net/gen/base/bases.csv");
        var bases = rows.Select(row =>
        {
            string entity = GenBaseTypesRules.RequireText(row, "entity");
            if (!Regex.IsMatch(entity, "^[a-z][a-z0-9_]*$"))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": entity '" + entity + "' is not lower snake");
            }

            string baseName = GenBaseTypesRules.RequireText(row, "base");
            if (!Regex.IsMatch(baseName, "^[A-Z][A-Za-z0-9]*$"))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": type name '" + baseName + "' is not Pascal");
            }

            string shape = GenBaseTypesRules.RequireText(row, "shape");
            if (!GenBaseTypesRules.Shapes.Contains(shape))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": unknown shape '" + shape + "'");
            }

            string status = GenBaseTypesRules.RequireText(row, "status");
            if (status != "proved" && status != "inferred")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": unknown status '" + status + "'");
            }

            string identity = GenBaseTypesRules.OptionalText(row, "identity");
            string identityType = GenBaseTypesRules.OptionalText(row, "identity_type");
            if (identity != "" && !GenBaseTypesRules.IdentityTypes.ContainsKey(identity))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": identity '" + identity + "' is not Id, Name or Ordinal");
            }

            if (identity == "" && identityType != "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": identity_type is set with no identity");
            }

            if (identity != "" && identityType != GenBaseTypesRules.IdentityTypes[identity])
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": identity " + identity + " carries type '" + identityType + "', not " + GenBaseTypesRules.IdentityTypes[identity]);
            }

            string identityEvidence = GenBaseTypesRules.OptionalText(row, "identity_evidence");
            if (identity != "" && identityEvidence == "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": identity " + identity + " has no identity_evidence");
            }

            string contentKind = GenBaseTypesRules.OptionalText(row, "content_kind");
            string save = GenBaseTypesRules.OptionalText(row, "save");
            string saveEvidence = GenBaseTypesRules.OptionalText(row, "save_evidence");
            if (save != "" && !GenBaseTypesRules.SaveForms.Contains(save))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": save '" + save + "' is not none, name, ordinal or both");
            }

            if (save != "" && saveEvidence == "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": save " + save + " has no save_evidence citation");
            }

            if (save == "" && saveEvidence != "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": save_evidence is set with no save form");
            }

            if (save != "" && shape != "definition-class")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a save form needs definition-class; " + SplitRule(baseName));
            }

            if (save != "" && contentKind == "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a save form needs a content_kind");
            }

            if (identity == "Ordinal" && !GenBaseTypesRules.OrdinalSaves.Contains(save))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": identity Ordinal means the save stores an index, so save must be ordinal or both, not '" +
                     (save == "" ? "empty" : save) + "'");
            }

            string locTitle = GenBaseTypesRules.OptionalText(row, "loc_title");
            string locDescription = GenBaseTypesRules.OptionalText(row, "loc_description");
            List<TemplatePart> locTitleParts = locTitle == ""
                ? new List<TemplatePart>()
                : GenBaseTypesRules.TemplateParts(locTitle, GenBaseTypesRules.RowLabel(row) + ": loc_title");
            List<TemplatePart> locDescriptionParts = locDescription == ""
                ? new List<TemplatePart>()
                : GenBaseTypesRules.TemplateParts(locDescription, GenBaseTypesRules.RowLabel(row) + ": loc_description");
            if (shape == "handle-struct" && (locTitle != "" || locDescription != ""))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a handle has no definition name to derive a loc key from; " + SplitRule(baseName));
            }

            string locEvidence = GenBaseTypesRules.OptionalText(row, "loc_evidence");
            if ((locTitle != "" || locDescription != "") && locEvidence == "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a loc key needs a loc_evidence citation");
            }

            string surfaceNote = GenBaseTypesRules.OptionalText(row, "surface_note");
            if (identity == "" && locTitle == "" && locDescription == "" && surfaceNote == "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": every Base answers with an identity or a loc key, or a surface_note saying why it cannot");
            }

            return new BaseInfo
            {
                Entity = entity,
                Base = baseName,
                Shape = shape,
                ContentKind = contentKind,
                Save = save,
                SaveEvidence = saveEvidence,
                Status = status,
                Note = GenBaseTypesRules.OptionalText(row, "note"),
                Locator = GenBaseTypesRules.OptionalText(row, "locator"),
                Identity = identity,
                IdentityType = identityType,
                IdentityEvidence = identityEvidence,
                LocTitle = locTitle,
                LocDescription = locDescription,
                LocTitleParts = locTitleParts,
                LocDescriptionParts = locDescriptionParts,
                LocEvidence = locEvidence,
                SurfaceNote = surfaceNote,
                EntityId = 0,
            };
        }).ToList();

        CensusKindMap.Owners(
            rows.Select(row => new CensusKindRow(
                GenBaseTypesRules.RowLabel(row),
                GenBaseTypesRules.OptionalText(row, "entity"),
                GenBaseTypesRules.OptionalText(row, "content_kind"),
                GenBaseTypesRules.OptionalText(row, CensusKindMap.OwnerColumn))),
            Fail);

        if (bases.Select(item => item.Entity).Distinct(StringComparer.Ordinal).Count() != bases.Count)
        {
            Fail("bases.csv: duplicate entity");
        }

        if (bases.Select(item => item.Base).Distinct(StringComparer.Ordinal).Count() != bases.Count)
        {
            Fail("bases.csv: duplicate Base name");
        }

        for (int index = 0; index < bases.Count; index += 1)
        {
            bases[index].EntityId = index;
        }

        enumsContext.BaseNames = new HashSet<string>(bases.Select(item => item.Base), StringComparer.Ordinal);
        return bases;
    }

    public static string SplitRule(string kindName)
    {
        return "split the kind: content keeps " + kindName + " (definition-class); the runtime instance becomes " +
               kindName + "Instance (handle-struct)";
    }

    public static bool OrdinalSave(BaseInfo baseInfo)
    {
        return baseInfo.Shape == "definition-class" && GenBaseTypesRules.OrdinalSaves.Contains(baseInfo.Save);
    }

    public static Dictionary<string, string> ParseContentSaves(string text, List<BaseInfo> bases)
    {
        List<Row> rows = GenBaseTypesRules.ParseCsv(text, "ck2net/gen/kinds.csv");
        GenBaseTypesRules.RequireColumns(rows, new[] { "kind", "family", "save" }, "ck2net/gen/kinds.csv");
        var byEntity = bases.ToDictionary(item => item.Entity, StringComparer.Ordinal);
        var byBase = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Row row in rows)
        {
            string kind = GenBaseTypesRules.RequireText(row, "kind");
            _ = GenBaseTypesRules.RequireText(row, "family");
            string save = GenBaseTypesRules.RequireText(row, "save");
            if (!GenBaseTypesRules.SaveForms.Contains(save))
            {
                Fail("ck2net/gen/kinds.csv row " + row.Line + ": unknown save form '" + save +
                     "'; the closed set is " + string.Join(", ", GenBaseTypesRules.SaveForms) + "");
            }

            string baseEntity = GenBaseTypesRules.OptionalText(row, "base");
            if (baseEntity == "")
            {
                baseEntity = kind;
            }

            if (!byEntity.ContainsKey(baseEntity))
            {
                Fail("ck2net/gen/kinds.csv kind '" + kind + "': base '" + baseEntity + "' has no row in " +
                     "ck2net/gen/base/bases.csv, so the kind has no Base and no save form to generate from");
            }

            if (byBase.ContainsKey(baseEntity))
            {
                Fail("ck2net/gen/kinds.csv row " + row.Line + ": base '" + baseEntity + "' appears twice");
            }

            byBase[baseEntity] = save;
        }

        return byBase;
    }

    public static FieldUnits ParseFieldUnits(string text)
    {
        var byKey = new Dictionary<string, string>(StringComparer.Ordinal);
        var declared = new List<FieldUnit>();
        if (text.Trim() == "")
        {
            return new FieldUnits { ByKey = byKey, Declared = declared, Used = new HashSet<string>(StringComparer.Ordinal) };
        }

        List<Row> rows = GenBaseTypesRules.ParseCsv(text, "ck2net/gen/fields.csv");
        GenBaseTypesRules.RequireColumns(rows, new[] { "kind", "script", "unit" }, "ck2net/gen/fields.csv");
        foreach (Row row in rows)
        {
            string unit = GenBaseTypesRules.OptionalText(row, "unit");
            if (unit == "")
            {
                continue;
            }

            if (!FieldUnitNames.Contains(unit))
            {
                Fail("ck2net/gen/fields.csv row " + row.Line + ": unknown unit '" + unit +
                     "'; the closed set is " + string.Join(", ", FieldUnitNames) + "");
            }

            string key = GenBaseTypesRules.RequireText(row, "kind") + "\0" + GenBaseTypesRules.RequireText(row, "script");
            if (byKey.ContainsKey(key))
            {
                Fail("ck2net/gen/fields.csv row " + row.Line + ": a second unit on " + key.Replace("\0", "/"));
            }

            byKey[key] = unit;
            declared.Add(new FieldUnit { Key = key, Unit = unit, Line = row.Line });
        }

        return new FieldUnits { ByKey = byKey, Declared = declared, Used = new HashSet<string>(StringComparer.Ordinal) };
    }

    public static ParsedMembers ParseMembers(string text, List<BaseInfo> bases, GenerationContext context, HashSet<long> ck2alIds, FieldUnits units)
    {
        List<Row> rows = GenBaseTypesRules.ParseCsv(text, "ck2net/gen/base/members.csv");
        GenBaseTypesRules.RequireColumns(rows, GenBaseTypesRules.MemberColumns, "ck2net/gen/base/members.csv");
        var byEntity = bases.ToDictionary(item => item.Entity, StringComparer.Ordinal);
        var byBase = bases.ToDictionary(item => item.Base, StringComparer.Ordinal);
        var seen = new Dictionary<string, Row>(StringComparer.Ordinal);
        var members = new List<Member>();
        int exempt = 0;
        int hand = 0;
        int generated = 0;
        var exemptRows = new List<ExemptRow>();

        foreach (Row row in rows)
        {
            string memberText = GenBaseTypesRules.OptionalText(row, "member");
            string status = GenBaseTypesRules.RequireText(row, "status");
            string sourceText = GenBaseTypesRules.RequireText(row, "source");
            List<string> sourceTokens = sourceText.Split('+').Select(token => token.Trim()).Where(token => token != "").ToList();
            if (sourceTokens.Count == 0 || sourceTokens.Any(token => !GenBaseTypesRules.SourceTokens.Contains(token)))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": unknown source '" + sourceText + "'");
            }

            string exemption = GenBaseTypesRules.OptionalText(row, "exemption");
            string setReason = GenBaseTypesRules.OptionalText(row, "set_reason");

            if (memberText == "")
            {
                if (status != "exempt")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": an empty member is only legal on an exempt row");
                }

                if (!GenBaseTypesRules.NonMemberCodes.Contains(exemption))
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": an exempt row needs a non-member exemption code, got '" + exemption + "'");
                }

                if (GenBaseTypesRules.SetReasons.Contains(exemption))
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": '" + exemption + "' is a set reason, not an exemption");
                }

                if (setReason != "")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": an exempt row cannot carry a set reason");
                }

                GenBaseTypesRules.RequireText(row, "locator");
                exempt += 1;
                exemptRows.Add(new ExemptRow
                {
                    Entity = GenBaseTypesRules.OptionalText(row, "entity"),
                    Script = GenBaseTypesRules.OptionalText(row, "script"),
                    Exemption = GenBaseTypesRules.OptionalText(row, "exemption"),
                    Line = row.Line,
                });
                continue;
            }

            if (status == "exempt")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": an exempt row cannot name a member");
            }

            string entity = GenBaseTypesRules.RequireText(row, "entity");
            string baseName = GenBaseTypesRules.RequireText(row, "base");
            if (!byEntity.TryGetValue(entity, out BaseInfo? baseInfo))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": entity '" + entity + "' has no row in bases.csv");
            }

            if (baseInfo.Base != baseName)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": base '" + baseName + "' is not the base for entity '" + entity + "'");
            }

            if (!byBase.ContainsKey(baseName))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": base '" + baseName + "' has no row in bases.csv");
            }

            string name = GenBaseTypesRules.MemberName(memberText, row);
            string key = baseName + "|" + name;
            if (seen.TryGetValue(key, out Row? earlier))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": duplicate member " + baseName + "." + name +
                     " (also row " + earlier.Line + "); set 'member' explicitly");
            }

            seen[key] = row;
            if (name == baseName)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": member '" + name + "' equals its Base name");
            }

            string accessText = GenBaseTypesRules.RequireText(row, "access");
            List<string> accessTokens = accessText.Split('+').Select(token => token.Trim()).Where(token => token != "").ToList();
            if (accessTokens.Count == 0)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": access is empty");
            }

            foreach (string token in accessTokens)
            {
                if (!GenBaseTypesRules.AccessTokens.Contains(token))
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": unknown access token '" + token + "'");
                }
            }

            bool accessHand = accessTokens.Contains("hand");
            if (accessHand && (accessTokens.Contains("get") || accessTokens.Contains("set") || status != "hand"))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": access=hand must stand alone and carry status=hand");
            }

            if (!accessHand && (!accessTokens.Contains("get") || !accessTokens.Contains("set")))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a generated member needs both get and set in access");
            }

            if (status == "hand" && !accessHand)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": status=hand requires access=hand");
            }

            OpValue get = GenBaseTypesRules.ParseGetOp(GenBaseTypesRules.RequireText(row, "get"), row);
            OpValue set = GenBaseTypesRules.ParseSetOp(GenBaseTypesRules.RequireText(row, "set"), row);
            long getWitness = GenBaseTypesRules.ParseNumber(row, "get_witness");
            long setWitness = GenBaseTypesRules.ParseNumber(row, "set_witness");
            string locator = GenBaseTypesRules.RequireText(row, "locator");

            if (getWitness != 0 && !ck2alIds.Contains(getWitness))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": get witness " + getWitness + " is not a CK2AL id");
            }

            if (setWitness != 0 && !ck2alIds.Contains(setWitness))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": set witness " + setWitness + " is not a CK2AL id");
            }

            if (get.Kind == "call" && !ck2alIds.Contains(get.Id!.Value))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": get call id " + get.Id.Value + " is not a CK2AL id");
            }

            if (set.Kind == "call" && !ck2alIds.Contains(set.Id!.Value))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": set call id " + set.Id.Value + " is not a CK2AL id");
            }

            if (!accessHand && getWitness == 0)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a generated member needs a get witness");
            }

            if (set.Kind == "raw" && setWitness == 0)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": set=raw needs a set witness");
            }

            if (set.Kind == "call" && setWitness == 0)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": set=call needs a set witness");
            }

            if (set.Kind == "refuse")
            {
                if (setReason == "")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": set=refuse needs a set reason");
                }

                if (!GenBaseTypesRules.SetReasons.Contains(setReason))
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": unknown set reason '" + setReason + "'");
                }

                if (setWitness != 0)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": set=refuse carries no set witness");
                }
            }
            else if (set.Kind == "do")
            {
                if (setWitness != 0)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": set=do carries no set witness");
                }
            }
            else if (setReason != "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a non-refusing setter cannot carry set_reason '" + setReason + "'");
            }

            if (exemption != "")
            {
                if (!GenBaseTypesRules.HandCodes.Contains(exemption))
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a member row exemption must be a hand code, got '" + exemption + "'");
                }

                if (!accessHand)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a hand exemption requires access=hand");
                }
            }

            if (accessHand && get.Kind != "hand")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": access=hand needs get=hand");
            }

            if (accessHand && set.Kind != "hand" && set.Kind != "refuse")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": access=hand needs set=hand or set=refuse");
            }

            string pathText = GenBaseTypesRules.OptionalText(row, "path");
            ParsedPath? path = pathText == "" ? null : GenBaseTypesRules.ParsePath(pathText, row);
            if (accessHand)
            {
                if (path != null)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a hand member cannot carry a path");
                }

                hand += 1;
                members.Add(new Member
                {
                    Base = baseInfo,
                    Entity = entity,
                    BaseName = baseName,
                    Name = name,
                    Script = GenBaseTypesRules.OptionalText(row, "script"),
                    CsType = GenBaseTypesRules.OptionalText(row, "cs_type"),
                    Default = GenBaseTypesRules.OptionalText(row, "default"),
                    Get = get,
                    Set = set,
                    Status = status,
                    GetWitness = getWitness,
                    SetWitness = setWitness,
                    Locator = locator,
                    Exemption = exemption,
                    SetReason = setReason,
                    Path = path,
                    PathText = pathText,
                    Source = sourceTokens,
                    Alias = GenBaseTypesRules.OptionalText(row, "alias"),
                    TokenId = GenBaseTypesRules.OptionalText(row, "token_id"),
                    Native = false,
                    Access = "hand",
                    Note = GenBaseTypesRules.OptionalText(row, "note"),
                    Line = row.Line,
                });
                continue;
            }

            if (!sourceTokens.Contains("content"))
            {
                if (baseInfo.Shape != "handle-struct")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a runtime member requires handle-struct; " + SplitRule(baseInfo.Base));
                }

                if (get.Kind != "raw" && get.Kind != "call")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a runtime getter is raw or call, not " + get.Kind);
                }

                if (get.Kind == "raw" && path == null)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": get=raw needs a path");
                }

                if (get.Kind == "call" && path != null)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": get=call has no path");
                }

                if (set.Kind != "raw" && set.Kind != "call" && set.Kind != "refuse" && set.Kind != "do")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a runtime setter is raw, call, refuse or do, not " + set.Kind);
                }

                if (set.Kind == "raw" && path == null)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": set=raw needs a path");
                }

                bool native = (get.Kind == "raw" || get.Kind == "call" || set.Kind == "raw" ||
                               set.Kind == "call" || set.Kind == "do") && status != "inferred";
                generated += 1;
                members.Add(new Member
                {
                    Base = baseInfo,
                    Entity = entity,
                    BaseName = baseName,
                    Name = name,
                    Script = GenBaseTypesRules.OptionalText(row, "script"),
                    CsType = GenBaseTypesRules.RequireText(row, "cs_type"),
                    Default = GenBaseTypesRules.OptionalText(row, "default"),
                    Get = get,
                    Set = set,
                    Status = status,
                    GetWitness = getWitness,
                    SetWitness = setWitness,
                    Locator = locator,
                    Exemption = exemption,
                    SetReason = setReason,
                    Path = path,
                    PathText = pathText,
                    Source = sourceTokens,
                    Alias = GenBaseTypesRules.OptionalText(row, "alias"),
                    TokenId = GenBaseTypesRules.OptionalText(row, "token_id"),
                    Native = native,
                    Access = "get+set",
                    Note = GenBaseTypesRules.OptionalText(row, "note"),
                    Line = row.Line,
                });
                continue;
            }

            if (sourceTokens.Contains("runtime"))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a row cannot be both content and runtime");
            }

            if (baseInfo.Shape != "definition-class")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a content member requires definition-class; " + SplitRule(baseInfo.Base));
            }

            if (get.Kind != "bag")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a content getter is bag, not " + get.Kind);
            }

            if (set.Kind != "bag" && set.Kind != "refuse")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a content setter is bag or refuse, not " + set.Kind);
            }

            string csType = GenBaseTypesRules.RequireText(row, "cs_type");
            if (!GenBaseTypesRules.CsTerminals.ContainsKey(csType) && !context.Enums.Contains(csType) &&
                !context.BaseNames.Contains(csType) && csType != "string" && !csType.StartsWith("IList<", StringComparison.Ordinal))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": unknown content cs_type '" + csType + "'");
            }

            string script = GenBaseTypesRules.OptionalText(row, "script");
            string unitKey = entity + "\0" + script;
            string unit = units.ByKey.TryGetValue(unitKey, out string? unitValue) ? unitValue : "";
            string memberType = csType;
            if (unit != "")
            {
                if (script == "")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a unit needs a script key");
                }

                UnitShape shape = Units[unit];
                if (csType != shape.Cs)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": unit '" + unit + "' needs store type '" + shape.Cs +
                         "', and the row types it '" + csType + "'");
                }

                if (path == null || path.Terminal != shape.Terminal)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": unit '" + unit + "' needs " + shape.Text + ", and the row's path is '" +
                         (pathText == "" ? "none" : pathText) + "'");
                }

                if (set.Kind != "bag")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a unit member records through the bag, and the row's setter is " + set.Kind);
                }

                memberType = shape.Member;
                units.Used.Add(unitKey);
            }

            generated += 1;
            var member = new Member
            {
                Base = baseInfo,
                Entity = entity,
                BaseName = baseName,
                Name = name,
                Script = script,
                CsType = memberType,
                Unit = unit,
                Default = GenBaseTypesRules.OptionalText(row, "default"),
                Get = get,
                Set = set,
                Status = status,
                GetWitness = getWitness,
                SetWitness = setWitness,
                Locator = locator,
                Exemption = exemption,
                SetReason = setReason,
                Path = path,
                PathText = pathText,
                Source = sourceTokens,
                Alias = GenBaseTypesRules.OptionalText(row, "alias"),
                TokenId = GenBaseTypesRules.OptionalText(row, "token_id"),
                Native = false,
                Access = "get+set",
                Note = GenBaseTypesRules.OptionalText(row, "note"),
                Line = row.Line,
            };
            if (!GenBaseTypesRules.BagTypesAgree(member, context))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": recorded type '" +
                     GenBaseTypesRules.ContentRecordedType(member, context) +
                     "' and read type '" + GenBaseTypesRules.ContentBagType(member) + "' disagree");
            }

            members.Add(member);
        }

        foreach (FieldUnit declared in units.Declared)
        {
            if (!units.Used.Contains(declared.Key))
            {
                Fail("ck2net/gen/fields.csv row " + declared.Line + ": unit '" + declared.Unit + "' on " +
                     declared.Key.Replace("\0", "/") + " names no generated member; the field has no row in members.csv");
            }
        }

        CheckSharedPaths(members);
        return new ParsedMembers
        {
            Members = members,
            Exempt = exempt,
            Hand = hand,
            Generated = generated,
            ExemptRows = exemptRows,
        };
    }

    private static string AddressOfPath(string text)
    {
        return Regex.Replace(text, "&(?:0x)?[0-9a-fA-F]+$", "");
    }

    public static void CheckSharedPaths(List<Member> members)
    {
        var groups = new Dictionary<string, List<Member>>(StringComparer.Ordinal);
        var order = new List<string>();
        foreach (Member member in members)
        {
            if (!member.Source.Contains("runtime"))
            {
                continue;
            }

            if (member.Path == null || member.PathText == "")
            {
                continue;
            }

            string key = member.BaseName + "\0" + AddressOfPath(member.PathText);
            if (!groups.TryGetValue(key, out List<Member>? group))
            {
                group = new List<Member>();
                groups[key] = group;
                order.Add(key);
            }

            group.Add(member);
        }

        foreach (string key in order)
        {
            List<Member> group = groups[key];
            if (group.Count < 2)
            {
                continue;
            }

            string address = AddressOfPath(group[0].PathText);
            var byName = group.ToDictionary(member => member.Name, StringComparer.Ordinal);
            var covered = new HashSet<string>(StringComparer.Ordinal);
            foreach (Member member in group)
            {
                string alias = member.Alias;
                if (alias == "" || alias == "canonical")
                {
                    continue;
                }

                if (alias == "mask")
                {
                    if (member.Path!.Mask == null)
                    {
                        Fail(GenBaseTypesRules.MemberLabel(member) + ": alias=mask but the path has no mask");
                    }

                    covered.Add(member.Name);
                    continue;
                }

                Match synonym = Regex.Match(alias, AliasSynonymPattern);
                if (synonym.Success)
                {
                    if (!byName.TryGetValue(synonym.Groups[1].Value, out Member? target))
                    {
                        Fail(GenBaseTypesRules.MemberLabel(member) + ": synonym '" + synonym.Groups[1].Value +
                             "' is not a member at the same address " + address);
                    }

                    covered.Add(member.Name);
                    continue;
                }

                if (Regex.IsMatch(alias, AliasOpenPattern))
                {
                    covered.Add(member.Name);
                    continue;
                }

                Fail(GenBaseTypesRules.MemberLabel(member) + ": alias '" + alias +
                     "' is not canonical, mask, synonym:<Member> or open:<token>");
            }

            foreach (Member member in group)
            {
                if (member.Alias == "canonical" && group.Any(other => other.Alias == "synonym:" + member.Name))
                {
                    covered.Add(member.Name);
                }
            }

            List<Member> uncovered = group.Where(member => !covered.Contains(member.Name)).ToList();
            if (uncovered.Count > 0)
            {
                Member other = group.First(member => !ReferenceEquals(member, uncovered[0]));
                Fail(GenBaseTypesRules.MemberLabel(uncovered[0]) + " and " + GenBaseTypesRules.MemberLabel(other) +
                     " share the address " + address +
                     "; declare alias=canonical/synonym:<Member> or alias=mask on both rows");
            }
        }
    }

    public static List<EnumGroup> ParseEnums(string text, string source)
    {
        List<Row> rows = GenBaseTypesRules.ParseCsv(text, source);
        var groups = new List<EnumGroup>();
        if (rows.Count == 0)
        {
            return groups;
        }

        GenBaseTypesRules.RequireColumns(rows, GenBaseTypesRules.EnumColumns, source);
        var index = new Dictionary<string, EnumGroup>(StringComparer.Ordinal);
        foreach (Row row in rows)
        {
            string name = GenBaseTypesRules.RequireText(row, "enum");
            if (!Regex.IsMatch(name, "^[a-z][a-z0-9_]*$"))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": enum name '" + name + "' is not lower snake");
            }

            string member = GenBaseTypesRules.RequireText(row, "name");
            long value = GenBaseTypesRules.ParseNumber(row, "value");
            string locator = GenBaseTypesRules.RequireText(row, "locator");
            string status = GenBaseTypesRules.RequireText(row, "status");
            if (status != "proved" && status != "inferred")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": unknown enum status '" + status + "'");
            }

            if (!index.TryGetValue(name, out EnumGroup? group))
            {
                group = new EnumGroup { Name = name };
                index[name] = group;
                groups.Add(group);
            }

            if (group.Values.Any(entry => entry.Member == member))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": duplicate " + name + "." + member);
            }

            if (group.Values.Any(entry => entry.Value == value))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": duplicate value " + value + " in " + name);
            }

            group.Values.Add(new EnumValue
            {
                Member = member,
                Name = GenBaseTypesRules.Pascal(member),
                Value = value,
                Locator = locator,
                Status = status,
            });
        }

        foreach (EnumGroup group in groups)
        {
            group.Values.Sort((left, right) => left.Value.CompareTo(right.Value));
        }

        return groups;
    }

    public static ModifierTable ParseModifiers(string text, List<BaseInfo> bases, List<Member> members)
    {
        const string source = "ck2net/gen/base/modifier-keys.csv";
        List<Row> rows = GenBaseTypesRules.ParseCsv(text, source);
        if (rows.Count == 0)
        {
            string header = Regex.Split(text, "\\r?\\n").FirstOrDefault(line => line.Trim() != "") ?? "";
            if (header != string.Join(",", ModifierColumns))
            {
                Fail(source + ": no rows and no header");
            }

            return new ModifierTable
            {
                ByEntity = new Dictionary<string, BaseInfo>(StringComparer.Ordinal),
                Properties = new List<ModifierProperty>(),
                KeysPerKind = 0,
                Counts = new Dictionary<string, int>(StringComparer.Ordinal)
                {
                    ["rows"] = 0, ["property"] = 0, ["string"] = 0, ["kind-field"] = 0,
                },
            };
        }

        var byEntity = new Dictionary<string, ModifierKind>(StringComparer.Ordinal);
        var entityOrder = new List<string>();
        var propertyByKey = new Dictionary<string, ModifierProperty>(StringComparer.Ordinal);
        var propertyOrder = new List<string>();
        var counts = new Dictionary<string, int>(StringComparer.Ordinal)
        {
            ["rows"] = 0, ["property"] = 0, ["string"] = 0, ["kind-field"] = 0,
        };
        foreach (Row row in rows)
        {
            string entity = GenBaseTypesRules.RequireText(row, "entity");
            BaseInfo? baseInfo = bases.FirstOrDefault(candidate => candidate.Entity == entity);
            if (baseInfo == null)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": entity '" + entity + "' has no row in bases.csv");
            }

            string baseName = GenBaseTypesRules.RequireText(row, "base");
            if (baseInfo.Base != baseName)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": base '" + baseName + "' is not the base for entity '" + entity + "'");
            }

            if (baseInfo.Shape != "definition-class")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": a modifier block needs definition-class; " + SplitRule(baseInfo.Base));
            }

            string key = GenBaseTypesRules.RequireText(row, "key");
            if (!Regex.IsMatch(key, "^[a-z][a-z0-9_]*$"))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": key '" + key + "' is not lower snake");
            }

            string cover = GenBaseTypesRules.RequireText(row, "cover");
            if (!ModifierCovers.Contains(cover))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": unknown cover '" + cover + "'");
            }

            string valueKind = GenBaseTypesRules.RequireText(row, "value_kind");
            if (!ModifierValueKinds.Contains(valueKind))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": unknown value_kind '" + valueKind + "'");
            }

            GenBaseTypesRules.RequireText(row, "locator");
            if (!byEntity.TryGetValue(entity, out ModifierKind? kind))
            {
                kind = new ModifierKind { Base = baseInfo };
                byEntity[entity] = kind;
                entityOrder.Add(entity);
            }

            if (kind.Keys.ContainsKey(key))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": " + baseName + " declares '" + key + "' twice");
            }

            kind.Keys[key] = row;
            kind.KeyOrder.Add(key);
            counts["rows"] += 1;
            counts[cover] += 1;

            if (cover == "property")
            {
                string member = GenBaseTypesRules.MemberName(GenBaseTypesRules.RequireText(row, "member"), row);
                long slot = GenBaseTypesRules.ParseNumber(row, "slot");
                if (slot >= ModifierSlots)
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": slot " + slot + " is past the " + ModifierSlots + "-slot array");
                }

                long tokenId = GenBaseTypesRules.ParseNumber(row, "token_id");
                var entry = new ModifierProperty
                {
                    Key = key,
                    Member = member,
                    Slot = slot,
                    TokenId = tokenId,
                    ValueKind = valueKind,
                    Locator = GenBaseTypesRules.RequireText(row, "locator"),
                    Note = GenBaseTypesRules.OptionalText(row, "note"),
                };
                if (propertyByKey.TryGetValue(key, out ModifierProperty? previous) &&
                    (previous.Member != member || previous.Slot != slot || previous.TokenId != tokenId || previous.ValueKind != valueKind))
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": '" + key + "' carries a different member, slot, token or value kind than the row another accepting kind declares");
                }

                // The first accepting kind in CSV order owns the shared ModifierBlock property
                // (address, locator and note): generated ModifierBlock.g.cs and the native slot
                // table must not change when a later kind adds a different row locator. Reordering
                // the accepting kinds therefore can change the generated table - keep the canonical
                // (artifact) rows first unless the table is intentionally regenerated.
                if (!propertyByKey.ContainsKey(key))
                {
                    propertyOrder.Add(key);
                    propertyByKey[key] = entry;
                }

                continue;
            }

            if (GenBaseTypesRules.OptionalText(row, "slot") != "")
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": only a built-in slot row carries a slot");
            }

            if (cover == "string")
            {
                if (GenBaseTypesRules.OptionalText(row, "member") != "")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a script-defined name has no property: clear 'member'");
                }

                if (GenBaseTypesRules.RequireText(row, "token_id") != "dynamic")
                {
                    Fail(GenBaseTypesRules.RowLabel(row) + ": a script-defined token is assigned at load, so token_id must be 'dynamic'");
                }

                continue;
            }

            string kindMember = GenBaseTypesRules.RequireText(row, "member");
            Member? own = members.FirstOrDefault(candidate => candidate.Entity == entity && candidate.Script == key);
            if (own == null)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": '" + key + "' is a kind field, but " + baseName + " has no members.csv member for it");
            }

            if (own.Name != kindMember)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": the kind field '" + key + "' is " + own.Name + ", not " + kindMember);
            }
        }

        List<ModifierKind> entities = entityOrder.OrderBy(entity => entity, StringComparer.Ordinal)
            .Select(entity => byEntity[entity]).ToList();
        List<string> first = entities[0].KeyOrder.OrderBy(key => key, StringComparer.Ordinal).ToList();
        foreach (ModifierKind kind in entities)
        {
            List<string> keys = kind.KeyOrder.OrderBy(key => key, StringComparer.Ordinal).ToList();
            List<string> missing = first.Where(key => !kind.Keys.ContainsKey(key)).ToList();
            List<string> extra = keys.Where(key => !first.Contains(key)).ToList();
            if (missing.Count > 0 || extra.Count > 0)
            {
                Fail(source + ": " + kind.Base.Base + " covers " + keys.Count + " keys, not the " + first.Count +
                     " every other accepting kind covers" +
                     (missing.Count > 0 ? "; missing " + string.Join(", ", missing) : "") +
                     (extra.Count > 0 ? "; extra " + string.Join(", ", extra) : ""));
            }
        }

        if (propertyByKey.Count != ModifierSlots)
        {
            Fail(source + ": " + propertyByKey.Count + " built-in keys, the block has " + ModifierSlots + " slots");
        }

        var slotOwner = new Dictionary<long, string>();
        foreach (string key in propertyOrder)
        {
            ModifierProperty property = propertyByKey[key];
            if (slotOwner.TryGetValue(property.Slot, out string? existingKey))
            {
                Fail(source + ": slot " + property.Slot + " is declared by '" + existingKey + "' and '" + property.Key + "'");
            }

            slotOwner[property.Slot] = property.Key;
        }

        for (long slot = 0; slot < ModifierSlots; slot += 1)
        {
            if (!slotOwner.ContainsKey(slot))
            {
                Fail(source + ": built-in slot " + slot + " has no key");
            }
        }

        List<ModifierProperty> properties = propertyOrder.Select(key => propertyByKey[key])
            .OrderBy(property => property.Slot).ToList();
        var names = new HashSet<string>(properties.Select(property => property.Member), StringComparer.Ordinal);
        if (names.Count != properties.Count)
        {
            Fail(source + ": two built-in keys produce the same ModifierBlock member");
        }

        return new ModifierTable
        {
            ByEntity = entityOrder.OrderBy(entity => entity, StringComparer.Ordinal)
                .ToDictionary(entity => entity, entity => byEntity[entity].Base, StringComparer.Ordinal),
            Properties = properties,
            KeysPerKind = first.Count,
            Counts = counts,
        };
    }

    public static HashSet<long> ReadCk2alIds(string path)
    {
        var ids = new HashSet<long>();
        string text = ToolCommon.ReadText(path);
        string[] lines = Regex.Split(text, "\\r?\\n");
        for (int index = 1; index < lines.Length; index += 1)
        {
            string line = lines[index];
            if (line == "")
            {
                continue;
            }

            int comma = line.IndexOf(',');
            string head = comma >= 0 ? line.Substring(0, comma) : line.Substring(0, Math.Max(0, line.Length - 1));
            double id = ToolCommon.JsNumber(head);
            if (ToolCommon.IsInteger(id) && id > 0)
            {
                ids.Add((long)id);
            }
        }

        return ids;
    }

    public static Dictionary<string, string> ParseDispatchArms(string path)
    {
        List<Row> rows = GenBaseTypesRules.ParseCsv(ToolCommon.ReadText(path), "ck2net/gen/census/key-dispatch.csv");
        GenBaseTypesRules.RequireColumns(rows, new[] { "key", "token_id", "dispatch", "arm_target_effect" },
            "ck2net/gen/census/key-dispatch.csv");
        var arms = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Row row in rows)
        {
            string token = GenBaseTypesRules.OptionalText(row, "token_id");
            if (token == "" || token == "0")
            {
                continue;
            }

            string arm = GenBaseTypesRules.OptionalText(row, "arm_target_effect");
            if (arms.TryGetValue(token, out string? previous) && previous != arm)
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": token " + token + " carries two effect arms");
            }

            arms[token] = arm;
        }

        return arms;
    }

    public static Dictionary<string, NativeKeyShape> ParseNativeKeyShapes(string path)
    {
        List<Row> rows = GenBaseTypesRules.ParseCsv(ToolCommon.ReadText(path), "ck2net/gen/base/native-keys.csv");
        GenBaseTypesRules.RequireColumns(rows, new[] { "entity", "script", "token_id", "shape", "encoding" },
            "ck2net/gen/base/native-keys.csv");
        var shapes = new Dictionary<string, NativeKeyShape>(StringComparer.Ordinal);
        foreach (Row row in rows)
        {
            string token = GenBaseTypesRules.OptionalText(row, "token_id");
            string entity = GenBaseTypesRules.OptionalText(row, "entity");
            if (token == "" || token == "0")
            {
                continue;
            }

            string key = token + "\0" + entity;
            var value = new NativeKeyShape
            {
                Shape = GenBaseTypesRules.RequireText(row, "shape"),
                Encoding = GenBaseTypesRules.RequireText(row, "encoding"),
                Script = GenBaseTypesRules.OptionalText(row, "script"),
            };
            if (shapes.TryGetValue(key, out NativeKeyShape? previous) &&
                (previous.Shape != value.Shape || previous.Encoding != value.Encoding))
            {
                Fail(GenBaseTypesRules.RowLabel(row) + ": token " + token + " has two value forms for " + entity);
            }

            shapes[key] = value;
        }

        return shapes;
    }

    public static int ApplyEffectSetters(List<Member> members, Dictionary<string, string> arms, Dictionary<string, NativeKeyShape> shapes)
    {
        int count = 0;
        foreach (Member member in members)
        {
            member.Effect = null;
            if (member.Set.Kind != "do")
            {
                continue;
            }

            if (member.Access != "get+set")
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do needs get+set");
            }

            if (member.Source.Contains("content"))
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do is a runtime member");
            }

            if (member.Entity != "character")
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do runs a character effect, so the member must be on character");
            }

            if (member.Status != "proved")
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do needs a proved getter");
            }

            if (member.Get.Kind != "raw" && member.Get.Kind != "call")
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do needs a raw or call getter to read the current value");
            }

            string token = member.TokenId;
            if (token == "" || token == "0")
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do needs a token id");
            }

            if (!arms.TryGetValue(token, out string? arm) || arm == "")
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do but token " + token + " has no effect arm");
            }

            if (!shapes.TryGetValue(token + "\0character", out NativeKeyShape? shape))
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do but token " + token + " has no native-key row");
            }

            string key = member.Script;
            if (key == "" || !Regex.IsMatch(key, ScriptKeyPattern))
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": an effect setter needs one script key, got '" + key + "'");
            }

            if (shape.Script != "" && shape.Script != key)
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": token " + token + " is the key '" + shape.Script +
                     "', not '" + key + "'");
            }

            if (member.CsType == "bool")
            {
                if (shape.Shape != "yes-no")
                {
                    Fail(GenBaseTypesRules.MemberLabel(member) + ": a bool placeholder needs a yes-no key, '" + key + "' is " + shape.Shape);
                }

                member.Effect = new EffectInfo { Kind = "bool", Key = key };
            }
            else if (EffectDeltaTypes.Contains(member.CsType))
            {
                if (shape.Shape != "numeric")
                {
                    Fail(GenBaseTypesRules.MemberLabel(member) + ": a numeric placeholder needs a numeric key, '" + key + "' is " + shape.Shape);
                }

                member.Effect = new EffectInfo { Kind = "delta", Key = key };
            }
            else
            {
                Fail(GenBaseTypesRules.MemberLabel(member) + ": set=do cannot carry a " + member.CsType + " member");
            }

            count += 1;
        }

        return count;
    }

    public static CensusCoverageResult CensusCoverage(string censusText, IEnumerable<CensusRow> rows)
    {
        List<Row> census = GenBaseTypesRules.ParseCsv(censusText, "ck2net/gen/census/events-decisions-2026-12-01.csv");
        var scripts = new Dictionary<string, HashSet<string>>(StringComparer.Ordinal);
        foreach (CensusRow item in rows)
        {
            string script = item.Script.Trim();
            if (script == "")
            {
                continue;
            }

            string entity = item.Entity.Trim();
            if (entity == "" || entity == "-")
            {
                continue;
            }

            if (!scripts.TryGetValue(entity, out HashSet<string>? set))
            {
                set = new HashSet<string>(StringComparer.Ordinal);
                scripts[entity] = set;
            }

            foreach (string token in script.Split('|'))
            {
                set.Add(token);
            }
        }

        var uncovered = new List<string>();
        int keys = 0;
        foreach (Row row in census)
        {
            string type = GenBaseTypesRules.RequireText(row, "type");
            if (type == "block-kind" || type == "directive")
            {
                continue;
            }

            string family = GenBaseTypesRules.RequireText(row, "family");
            string key = GenBaseTypesRules.RequireText(row, "key");
            keys += 1;
            bool option = family == "events" && key.StartsWith("option.", StringComparison.Ordinal);
            string entity = option ? "event_option" : family == "events" ? "event" : family == "decisions" ? "decision" : "";
            string script = option ? key.Substring("option.".Length) : key;
            if (entity == "" || !(scripts.TryGetValue(entity, out HashSet<string>? set) && set.Contains(script)))
            {
                uncovered.Add(family + "/" + key);
            }
        }

        return new CensusCoverageResult { Keys = keys, Uncovered = uncovered };
    }
}
