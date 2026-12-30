using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class ImportBaseMembersOutput
{
    private sealed class ModifierEvidence
    {
        public string Key = "";
        public string Slot = "";
        public string TokenId = "";
        public string ValueKind = "";
        public string Member = "";
        public string Locator = "";
        public string Note = "";
        public long Line;
    }

    private sealed class PerEntity
    {
        public string Base = "";
        public int Members;
        public int Hand;
        public int Proved;
        public int Inferred;
    }

    private static Dictionary<string, int> CountValues(IEnumerable<string> values)
    {
        var map = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (string value in values)
        {
            map[value] = (map.TryGetValue(value, out int current) ? current : 0) + 1;
        }

        return map;
    }

    public static int PublishRun(ImportBaseMembersSources sources, ImportRowsResult state, bool check)
    {
        Dictionary<string, string> censusAlias = state.CENSUS_ALIAS;
        Dictionary<string, Row> censusKinds = state.CensusKinds;
        List<Row> censusRows = state.CensusRows;
        List<Row> content = state.Content;
        int contentSkipped = state.ContentSkipped;
        int keptFieldRows = state.KeptFieldRows;
        List<string> mergedKeys = state.MergedKeys;
        int mergedRows = state.MergedRows;
        List<Row> namedNav = state.NamedNav;
        HashSet<string> navKeys = state.NavKeys;
        List<Row> navSwitches = state.NavSwitches;
        int nonDefinition = state.NonDefinition;
        int overridesApplied = state.OverridesApplied;
        List<MemberRow> rows = state.Rows;
        List<Row> runtime = state.Runtime;
        List<Row> runtimeEvidence = state.RuntimeEvidence;
        int sharedApplied = state.SharedApplied;
        List<Row> sharedPaths = state.SharedPaths;
        Dictionary<string, int> stepCounts = state.StepCounts;
        List<Row> unnamedNav = state.UnnamedNav;

        var memberByBase = new Dictionary<string, Dictionary<string, MemberRow>>(StringComparer.Ordinal);
        foreach (MemberRow row in rows)
        {
            if (row.Status == "exempt")
            {
                continue;
            }

            if (!memberByBase.TryGetValue(row.Entity, out Dictionary<string, MemberRow>? members))
            {
                members = new Dictionary<string, MemberRow>(StringComparer.Ordinal);
                memberByBase[row.Entity] = members;
            }

            if (members.TryGetValue(row.Member, out MemberRow? existing))
            {
                ImportBaseMembersSources.Fail("collision in " + row.BaseName + ": '" + existing.Script + "' and '" + row.Script + "' both name " + row.Member + "; set member explicitly in overrides.csv");
            }

            members[row.Member] = row;
        }

        var keySeen = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (MemberRow row in rows)
        {
            if (row.Source != "runtime" && row.Source != "link")
            {
                continue;
            }

            if (row.Script == "")
            {
                continue;
            }

            keySeen[row.Script] = (keySeen.TryGetValue(row.Script, out int current) ? current : 0) + 1;
        }

        foreach (Row row in runtime)
        {
            string key = sources.Text(row, "key");
            if (!keySeen.ContainsKey(key))
            {
                ImportBaseMembersSources.Fail("key '" + key + "' has no members.csv row");
            }
        }

        if (keySeen.Count != runtime.Count)
        {
            ImportBaseMembersSources.Fail("runtime and link rows cover " + keySeen.Count + " keys, not " + runtime.Count);
        }

        if (keySeen.Count != navKeys.Count + runtime.Count(row => !navKeys.Contains(sources.Text(row, "key"))))
        {
            ImportBaseMembersSources.Fail("a nav key is covered twice or a runtime key is missing");
        }

        List<MemberRow> contentRows = rows.Where(row => row.Source == "content").ToList();
        foreach (Row row in content)
        {
            string status = sources.Text(row, "status");
            if (status == "kind-summary" || status == "no-handler-found")
            {
                continue;
            }

            string kind = row["kind"];
            string key = row["key"];
            string? entity = sources.EntityByContentKind.TryGetValue(row["kind"], out string? entityValue) ? entityValue : null;
            if (!contentRows.Any(candidate => candidate.Script == key && candidate.Entity == entity))
            {
                ImportBaseMembersSources.Fail("content field " + kind + "/" + key + " has no members.csv row");
            }
        }

        var censusRowEntities = new HashSet<string>(StringComparer.Ordinal) { "event", "event_option", "decision" };
        var censusCovered = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (MemberRow row in rows)
        {
            if (row.Source != "content" || !censusRowEntities.Contains(row.Entity))
            {
                continue;
            }

            foreach (string script in row.Script.Split('|'))
            {
                if (script == "")
                {
                    continue;
                }

                string key = (row.Entity == "decision" ? "decisions/" : "events/") +
                             (row.Entity == "event_option" ? "option." + script : script);
                censusCovered[key] = (censusCovered.TryGetValue(key, out int current) ? current : 0) + 1;
            }
        }

        var censusUncovered = new List<string>();
        int censusKeys = 0;
        foreach (Row row in censusRows)
        {
            string type = sources.Text(row, "type");
            if (type == "block-kind" || type == "directive")
            {
                continue;
            }

            string family = sources.Text(row, "family");
            string key = sources.Text(row, "key");
            string canonical = censusAlias.TryGetValue(key, out string? alias) ? alias : key;
            censusKeys += 1;
            if (!censusCovered.ContainsKey(family + "/" + canonical))
            {
                censusUncovered.Add(family + "/" + key);
            }
        }

        if (censusUncovered.Count > 0)
        {
            ImportBaseMembersSources.Fail("census: " + censusUncovered.Count + " of " + censusKeys + " key(s) have no members.csv row: " + string.Join(", ", censusUncovered));
        }

        foreach (KeyValuePair<string, int> pair in censusCovered)
        {
            if (pair.Value > 1)
            {
                ImportBaseMembersSources.Fail("census: key '" + pair.Key + "' has " + pair.Value + " members.csv rows, not one");
            }
        }

        const string modifierEvidencePath = "ck2net/gen/census/modifier-keys-2026-12-01.csv";
        const string builtinStorePattern = "^\\+0x28\\+4\\*([0-9]+):i32$";
        const string customStore = "+0x328{u32 token,i32 value}";
        const int builtinSlots = 191;
        string[] modifierColumns = { "entity", "base", "key", "member", "slot", "token_id", "value_kind", "cover", "locator", "note" };

        List<Row> modifierEvidence = sources.ParseCsv(sources.ModifiersPath, modifierEvidencePath);
        sources.RequireColumns(modifierEvidence, new[]
        {
            "key", "token_id", "type", "value_kind", "store_path", "applies_to", "locator", "status", "note",
        }, modifierEvidencePath);
        string ModifierWhere(Row row)
        {
            return modifierEvidencePath + " row " + row.Line;
        }

        string BareLocator(string value)
        {
            return string.Join("; ", value.Split(';').Select(term => Regex.Replace(term.Trim(), "^artifact:", "")));
        }

        var modifierKeys = new Dictionary<string, ModifierEvidence>(StringComparer.Ordinal);
        var modifierKeyOrder = new List<string>();
        var acceptingKinds = new List<(string Kind, string Entity)>();
        var acceptingKeys = new HashSet<string>(StringComparer.Ordinal);
        foreach (Row row in modifierEvidence)
        {
            string key = sources.Required(row, "key");
            if (!Regex.IsMatch(key, "^[a-z][a-z0-9_]*$"))
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": key '" + key + "' is not lower snake");
            }

            if (modifierKeys.ContainsKey(key))
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": duplicate key '" + key + "'");
            }

            if (sources.Required(row, "status") != "proved")
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": status '" + sources.Text(row, "status") + "' is not proved");
            }

            if (sources.Required(row, "type") != "i32")
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": type '" + sources.Text(row, "type") + "' is not i32");
            }

            string valueKind = sources.Required(row, "value_kind");
            if (valueKind != "int" && valueKind != "percent")
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": value_kind '" + valueKind + "' is not int or percent");
            }

            string storePath = sources.Required(row, "store_path");
            Match builtin = Regex.Match(storePath, builtinStorePattern);
            string slot = "";
            if (builtin.Success)
            {
                long slotNumber = (long)ToolCommon.JsNumber(builtin.Groups[1].Value);
                if (slotNumber >= builtinSlots)
                {
                    ImportBaseMembersSources.Fail(ModifierWhere(row) + ": slot " + slotNumber + " is past the " + builtinSlots + "-slot array");
                }

                slot = slotNumber.ToString();
                if (!Regex.IsMatch(sources.Text(row, "token_id"), "^[0-9]+$"))
                {
                    ImportBaseMembersSources.Fail(ModifierWhere(row) + ": a built-in key needs the integer token_id of its descriptor, has '" + sources.Text(row, "token_id") + "'");
                }
            }
            else if (storePath != customStore)
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": store_path '" + storePath + "' is neither the built-in array nor the custom vector");
            }
            else if (sources.Text(row, "token_id") != "dynamic")
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": a script-defined name has no token id in the binary, so token_id must be 'dynamic'");
            }

            string locator = BareLocator(sources.Required(row, "locator"));
            string member = "";
            if (builtin.Success)
            {
                member = ToolCommon.Pascal(key);
                if (!Regex.IsMatch(member, "^[A-Z][A-Za-z0-9_]*$"))
                {
                    ImportBaseMembersSources.Fail(ModifierWhere(row) + ": key '" + key + "' does not produce a Pascal member ('" + member + "')");
                }

                if (ImportBaseMembersSources.Keywords.Contains(member))
                {
                    ImportBaseMembersSources.Fail(ModifierWhere(row) + ": '" + member + "' is a C# keyword");
                }
            }

            List<string> kinds = sources.Required(row, "applies_to").Split('+').Select(kind => kind.Trim()).Where(kind => kind != "").ToList();
            if (kinds.Count == 0)
            {
                ImportBaseMembersSources.Fail(ModifierWhere(row) + ": applies_to is empty");
            }

            foreach (string kind in kinds)
            {
                if (!sources.EntityByContentKind.TryGetValue(kind, out string? entity))
                {
                    ImportBaseMembersSources.Fail(ModifierWhere(row) + ": applies_to kind '" + kind + "' has no bases.csv content_kind");
                }

                if (sources.ShapeByEntity[entity] != "definition-class")
                {
                    ImportBaseMembersSources.Fail(ModifierWhere(row) + ": kind '" + kind + "' is " + sources.ShapeByEntity[entity] +
                        "; a modifier block on a runtime handle is a live-object write, so it has no builder: split the kind and keep " +
                        sources.BaseByEntity[entity] + " for the content side");
                }

                if (acceptingKeys.Add(kind + "\0" + entity))
                {
                    acceptingKinds.Add((kind, entity));
                }
            }

            modifierKeys[key] = new ModifierEvidence
            {
                Key = key,
                Slot = slot,
                TokenId = sources.Text(row, "token_id"),
                ValueKind = valueKind,
                Member = member,
                Locator = locator,
                Note = sources.Text(row, "note"),
                Line = row.Line,
            };
            modifierKeyOrder.Add(key);
        }

        var modifierKindLocator = new Dictionary<string, string>(StringComparer.Ordinal);
        var modifierKindNote = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Row row in sources.ModifierKinds)
        {
            string kind = sources.Required(row, "kind");
            string explicitEntity = sources.Text(row, "entity");
            string entity = "";
            if (explicitEntity != "")
            {
                if (!sources.BaseByEntity.ContainsKey(explicitEntity))
                {
                    ImportBaseMembersSources.Fail("modifier-kinds.csv row " + row.Line + ": entity '" + explicitEntity + "' has no bases.csv row");
                }

                entity = explicitEntity;
            }
            else if (!sources.EntityByContentKind.TryGetValue(kind, out string? owner))
            {
                ImportBaseMembersSources.Fail("modifier-kinds.csv row " + row.Line + ": kind '" + kind + "' has no bases.csv content_kind");
            }
            else
            {
                entity = owner;
            }

            if (sources.ShapeByEntity[entity] != "definition-class")
            {
                ImportBaseMembersSources.Fail("modifier-kinds.csv row " + row.Line + ": entity '" + entity + "' is " + sources.ShapeByEntity[entity] +
                    "; a modifier block needs definition-class");
            }

            if (!acceptingKeys.Add(kind + "\0" + entity))
            {
                ImportBaseMembersSources.Fail("modifier-kinds.csv row " + row.Line + ": kind '" + kind + "' on entity '" + entity + "' already declares the modifier vocabulary");
            }

            acceptingKinds.Add((kind, entity));
            modifierKindLocator[kind + "\0" + entity] = sources.Required(row, "locator");
            modifierKindNote[kind + "\0" + entity] = sources.Text(row, "note");
        }

        var slotOwner = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (ModifierEvidence entry in modifierKeys.Values)
        {
            if (entry.Slot == "")
            {
                continue;
            }

            if (slotOwner.TryGetValue(entry.Slot, out string? owner))
            {
                ImportBaseMembersSources.Fail("modifier keys: slot " + entry.Slot + " is declared by '" + owner + "' and '" + entry.Key + "'");
            }

            slotOwner[entry.Slot] = entry.Key;
        }

        if (slotOwner.Count != builtinSlots)
        {
            ImportBaseMembersSources.Fail("modifier keys: " + slotOwner.Count + " built-in slots declared, the block has " + builtinSlots);
        }

        for (int slot = 0; slot < builtinSlots; slot += 1)
        {
            if (!slotOwner.ContainsKey(slot.ToString()))
            {
                ImportBaseMembersSources.Fail("modifier keys: built-in slot " + slot + " has no key");
            }
        }

        if (acceptingKinds.Count == 0)
        {
            ImportBaseMembersSources.Fail("modifier keys: no accepting kind");
        }

        var memberByEntityScript = new Dictionary<string, MemberRow>(StringComparer.Ordinal);
        foreach (MemberRow row in rows)
        {
            if (row.Status == "exempt")
            {
                continue;
            }

            memberByEntityScript[row.Entity + "\0" + row.Script] = row;
        }

        var modifierRows = new List<Dictionary<string, string>>();
        foreach ((string kind, string entity) in acceptingKinds
                     .OrderBy(target => target.Kind, StringComparer.Ordinal)
                     .ThenBy(target => target.Entity, StringComparer.Ordinal))
        {
            string baseName = sources.BaseByEntity[entity];
            string targetKey = kind + "\0" + entity;
            foreach (ModifierEvidence entry in modifierKeyOrder.Select(key => modifierKeys[key])
                         .OrderBy(entry => entry.Key, StringComparer.Ordinal))
            {
                MemberRow? own = memberByEntityScript.TryGetValue(entity + "\0" + entry.Key, out MemberRow? ownValue) ? ownValue : null;
                if (own != null)
                {
                    string? handler = sources.HandlerByKind.TryGetValue(kind, out string? handlerValue) ? handlerValue : null;
                    long? ctor = sources.CtorByKind.TryGetValue(kind, out long? ctorValue) ? ctorValue : null;
                    var bodies = new List<string>();
                    if (!string.IsNullOrEmpty(handler))
                    {
                        bodies.Add(handler!);
                    }

                    if (ctor != null)
                    {
                        bodies.Add(ctor.Value.ToString("x"));
                    }

                    if (bodies.Count == 0)
                    {
                        ImportBaseMembersSources.Fail(modifierEvidencePath + " row " + entry.Line + ": '" + entry.Key + "' is a kind-field exemption but " + baseName +
                            " has no handler in ck2net/gen/census/content-fields-2026-11-30.csv to prove it");
                    }

                    Match proving = Regex.Match(own.Locator, "^(?:artifact:)?(?:[^#]*[/])?0x([0-9a-fA-F]+)(?:_FUN_|#L)");
                    string provingDigits = proving.Success ? proving.Groups[1].Value.ToLowerInvariant() : "";
                    if (!proving.Success || !bodies.Contains(provingDigits))
                    {
                        ImportBaseMembersSources.Fail(modifierEvidencePath + " row " + entry.Line + ": '" + entry.Key + "' is a kind-field exemption but its member locator '" +
                            own.Locator + "' is not the " + kind + " handler 0x" + (handler ?? "undefined") +
                            (ctor == null ? "" : " (or its ctor 0x" + ctor.Value.ToString("x") + ")") +
                            "; the exemption would be a name match, not a proved arm");
                    }

                    modifierRows.Add(new Dictionary<string, string>(StringComparer.Ordinal)
                    {
                        ["entity"] = entity,
                        ["base"] = baseName,
                        ["key"] = entry.Key,
                        ["member"] = own.Member,
                        ["slot"] = "",
                        ["token_id"] = entry.TokenId,
                        ["value_kind"] = entry.ValueKind,
                        ["cover"] = "kind-field",
                        ["locator"] = own.Locator,
                        ["note"] = "the kind's own field (" + (own.Path == "" ? "its own slot" : own.Path) + "): the handler's own arm stores it, so the vocabulary fallback is not reached",
                    });
                    continue;
                }

                if (entry.Slot != "")
                {
                    modifierRows.Add(new Dictionary<string, string>(StringComparer.Ordinal)
                    {
                        ["entity"] = entity,
                        ["base"] = baseName,
                        ["key"] = entry.Key,
                        ["member"] = entry.Member,
                        ["slot"] = entry.Slot,
                        ["token_id"] = entry.TokenId,
                        ["value_kind"] = entry.ValueKind,
                        ["cover"] = "property",
                        ["locator"] = modifierKindLocator.TryGetValue(targetKey, out string? propertyLocator) ? propertyLocator : entry.Locator,
                        ["note"] = modifierKindNote.TryGetValue(targetKey, out string? propertyNote) ? propertyNote : entry.Note,
                    });
                    continue;
                }

                modifierRows.Add(new Dictionary<string, string>(StringComparer.Ordinal)
                {
                    ["entity"] = entity,
                    ["base"] = baseName,
                    ["key"] = entry.Key,
                    ["member"] = "",
                    ["slot"] = "",
                    ["token_id"] = "dynamic",
                    ["value_kind"] = entry.ValueKind,
                    ["cover"] = "string",
                    ["locator"] = modifierKindLocator.TryGetValue(targetKey, out string? stringLocator) ? stringLocator : entry.Locator,
                    ["note"] = modifierKindNote.TryGetValue(targetKey, out string? stringNote) ? stringNote : entry.Note,
                });
            }
        }

        string modifierOutput = ImportBaseMembersSources.CsvLine(modifierColumns) + "\n" +
            string.Join("\n", modifierRows.Select(row => ImportBaseMembersSources.CsvLine(
                modifierColumns.Select(column => row.TryGetValue(column, out string? value) ? value : "")))) + "\n";

        List<MemberRow> sortedRows = rows.OrderBy(row => row.Source, StringComparer.Ordinal)
            .ThenBy(row => row.Entity, StringComparer.Ordinal)
            .ThenBy(row => row.Script, StringComparer.Ordinal)
            .ToList();
        var lines = new List<string> { ImportBaseMembersSources.CsvLine(ImportBaseMembersSources.Columns) };
        foreach (MemberRow row in sortedRows)
        {
            List<string> values = ImportBaseMembersSources.Columns.Select(column =>
            {
                if (column == "entity" && row.Entity == "")
                {
                    return "-";
                }

                return row.Value(column);
            }).ToList();
            lines.Add(ImportBaseMembersSources.CsvLine(values));
        }

        string output = string.Join("\n", lines) + "\n";

        int censusRowCount = stepCounts.Where(pair => pair.Key.StartsWith("10 census", StringComparison.Ordinal)).Sum(pair => pair.Value);
        int manualRows = stepCounts.TryGetValue("manual hand", out int manualValue) ? manualValue : 0;
        int manualContentRows = stepCounts.TryGetValue("manual content", out int manualContentValue) ? manualContentValue : 0;
        int expectedRows = runtime.Count + (content.Count - contentSkipped) + nonDefinition + censusRowCount +
                           sources.KeylessRows.Count + manualRows + manualContentRows;
        if (expectedRows != rows.Count)
        {
            int delta = rows.Count - expectedRows;
            ImportBaseMembersSources.Fail("row count: the steps predict " + expectedRows + " rows, the manifest holds " + rows.Count +
                " (" + (delta > 0 ? "+" : "") + delta + "): a step emitted or dropped a row its inputs do not account for");
        }

        var perEntity = new Dictionary<string, PerEntity>(StringComparer.Ordinal);
        var perEntityOrder = new List<string>();
        foreach (MemberRow row in sortedRows)
        {
            if (row.Status == "exempt")
            {
                continue;
            }

            if (!perEntity.TryGetValue(row.Entity, out PerEntity? entry))
            {
                entry = new PerEntity { Base = row.BaseName };
                perEntity[row.Entity] = entry;
                perEntityOrder.Add(row.Entity);
            }

            entry.Members += 1;
            switch (row.Status)
            {
                case "hand": entry.Hand += 1; break;
                case "proved": entry.Proved += 1; break;
                case "inferred": entry.Inferred += 1; break;
            }
        }

        var outLines = new List<string>
        {
            "import-base-members: " + (check ? "check" : "write") + " " + sources.OutPath.Substring(sources.Root.Length + 1),
            "inputs: runtime " + runtime.Count + " keys, content " + content.Count + " rows (" + contentSkipped +
            " kind rows: " + (contentSkipped - nonDefinition) + " covered by a Base, " + nonDefinition + " written as exemptions), nav " +
            navSwitches.Count + " (named " + namedNav.Count + ", unnamed " + unnamedNav.Count + " skipped)",
        };
        Dictionary<string, int> mergedFinal = CountValues(mergedKeys.Select(key =>
        {
            MemberRow? row = sortedRows.FirstOrDefault(candidate =>
                candidate.Script == key && (candidate.Source == "runtime" || candidate.Source == "link"));
            return row == null ? "missing" : row.Source + "/" + row.Status;
        }));
        outLines.Add("runtime evidence: " + runtimeEvidence.Count + " rows for " + runtime.Count + " keys; " +
                     mergedKeys.Count + " keys had 2+ rows (" + mergedRows + " rows merged: " + keptFieldRows +
                     " kept the field row, " + (mergedKeys.Count - keptFieldRows) + " kept the primary factory row; final " +
                     string.Join(", ", mergedFinal.OrderBy(pair => pair.Key, StringComparer.Ordinal).Select(pair => pair.Key + " " + pair.Value)) + ")");
        foreach (KeyValuePair<string, int> pair in stepCounts.OrderBy(pair => pair.Key, StringComparer.Ordinal))
        {
            outLines.Add("  step " + pair.Key + ": " + pair.Value);
        }

        outLines.Add("rows: expected " + expectedRows + " actual " + rows.Count);
        outLines.Add("status: " + string.Join(", ", CountValues(sortedRows.Select(row => row.Status))
            .OrderBy(pair => pair.Key, StringComparer.Ordinal).Select(pair => pair.Key + " " + pair.Value)));
        outLines.Add("get:    " + string.Join(", ", CountValues(sortedRows.Select(row => row.Get))
            .OrderBy(pair => pair.Key, StringComparer.Ordinal).Select(pair => pair.Key + " " + pair.Value)));
        List<KeyValuePair<string, int>> setOps = CountValues(sortedRows.Select(row => row.Set))
            .OrderBy(pair => pair.Key, StringComparer.Ordinal).ToList();
        if (!setOps.Any(pair => pair.Key.StartsWith("call:", StringComparison.Ordinal)))
        {
            setOps.Add(new KeyValuePair<string, int>("call:<id>", 0));
        }

        outLines.Add("set:    " + string.Join(", ", setOps.Select(pair => pair.Key + " " + pair.Value)));
        outLines.Add("access: " + string.Join(", ", CountValues(sortedRows.Select(row => row.Access))
            .OrderBy(pair => pair.Key, StringComparer.Ordinal).Select(pair => pair.Key + " " + pair.Value)));
        outLines.Add("exemption: " + string.Join(", ", CountValues(sortedRows.Where(row => row.Exemption != "").Select(row => row.Exemption))
            .OrderBy(pair => pair.Key, StringComparer.Ordinal).Select(pair => pair.Key + " " + pair.Value)));
        outLines.Add("set_reason: " + string.Join(", ", CountValues(sortedRows.Where(row => row.SetReason != "").Select(row => row.SetReason))
            .OrderBy(pair => pair.Key, StringComparer.Ordinal).Select(pair => pair.Key + " " + pair.Value)));
        outLines.Add("bases: " + sources.BaseByEntity.Count + " (" + memberByBase.Count + " with members, " +
                     (sources.BaseByEntity.Count - memberByBase.Count) + " empty)");
        int kindsWithMembers = sources.EntityByContentKind.Keys.Count(kind => memberByBase.ContainsKey(sources.EntityByContentKind[kind]));
        outLines.Add("census kinds: " + censusKinds.Count + " = " + sources.EntityByContentKind.Count + " with a Base (" +
                     kindsWithMembers + " with members, " + (sources.EntityByContentKind.Count - kindsWithMembers) + " empty) + " +
                     nonDefinition + " non-definition exemptions");
        outLines.Add("members per entity:");
        List<KeyValuePair<string, PerEntity>> orderedEntities = perEntity.OrderByDescending(pair => pair.Value.Members)
            .ThenBy(pair => pair.Key, StringComparer.Ordinal).ToList();
        foreach (KeyValuePair<string, PerEntity> pair in orderedEntities)
        {
            PerEntity entry = pair.Value;
            outLines.Add("  " + pair.Key + " " + entry.Base + ": " + entry.Members + " (proved " + entry.Proved + ", hand " + entry.Hand + ", inferred " + entry.Inferred + ")");
        }

        int renamed = sortedRows.Count(row => sources.Overrides.Any(overrideRow =>
            overrideRow.Applied && sources.Text(overrideRow, "member") != "" && row.Source == sources.Text(overrideRow, "source") &&
            row.Script == sources.Text(overrideRow, "script") && sources.Text(overrideRow, "member") != ToolCommon.Pascal(row.Script)));
        outLines.Add("overrides applied: " + overridesApplied + " (member renames " + renamed + ")");
        outLines.Add("shared addresses: " + sharedApplied + " classified rows (" +
                     string.Join(", ", CountValues(sharedPaths.Select(entry => sources.Text(entry, "verdict")))
                         .OrderBy(pair => pair.Key, StringComparer.Ordinal).Select(pair => pair.Key + " " + pair.Value)) + ")");
        Dictionary<string, int> modifierCovers = CountValues(modifierRows.Select(row => row["cover"]));
        outLines.Add("census: " + censusKeys + " event/decision keys over " + censusRowCount + " rows, 0 uncovered; " +
                     "event " + sortedRows.Count(row => row.Entity == "event") + " rows, event_option " +
                     sortedRows.Count(row => row.Entity == "event_option") + " rows, decision " +
                     sortedRows.Count(row => row.Entity == "decision") + " rows");
        outLines.Add("modifier keys: " + acceptingKinds.Count + " accepting kinds x " + modifierKeys.Count + " keys = " + modifierRows.Count +
                     " rows (property " + (modifierCovers.TryGetValue("property", out int propCount) ? propCount : 0) +
                     ", script-defined " + (modifierCovers.TryGetValue("string", out int stringCount) ? stringCount : 0) +
                     ", kind field " + (modifierCovers.TryGetValue("kind-field", out int kindCount) ? kindCount : 0) +
                     "); built-in slots " + slotOwner.Count + " of " + builtinSlots +
                     ", script-defined names " + modifierKeys.Values.Count(entry => entry.Slot == ""));
        outLines.Add("collisions resolved: 0 of 0 - every member name is unique within its Base");
        outLines.Add("addresses without a CK2AL id: " + sources.AddressesWithoutId.Count);
        Console.Write(string.Join("\n", outLines) + "\n");

        void Publish(string path, string contents)
        {
            string temporary = path + ".tmp";
            ToolCommon.WriteText(temporary, contents);
            File.Move(temporary, path, true);
        }

        string? ReadCommitted(string path)
        {
            try
            {
                return ToolCommon.ReadText(path);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                return null;
            }
        }

        var outputs = new[] { (Path: sources.OutPath, Contents: output), (Path: sources.OutModifiersPath, Contents: modifierOutput) };

        string Drift(string committed, string contents, int labelCells)
        {
            List<string> Body(string text) => text.Split('\n').Where(line => line != "").Skip(1).ToList();
            string KeyOf(string line) => string.Join("/", line.Split(',').Take(labelCells));
            var fileByKey = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (string line in Body(committed))
            {
                fileByKey[KeyOf(line)] = line;
            }

            var importByKey = new Dictionary<string, string>(StringComparer.Ordinal);
            foreach (string line in Body(contents))
            {
                importByKey[KeyOf(line)] = line;
            }

            List<string> onlyImport = importByKey.Keys.Where(key => !fileByKey.ContainsKey(key)).ToList();
            List<string> onlyFile = fileByKey.Keys.Where(key => !importByKey.ContainsKey(key)).ToList();
            List<string> changed = importByKey.Keys.Where(key => fileByKey.ContainsKey(key) && fileByKey[key] != importByKey[key]).ToList();
            string ListText(List<string> keys) => string.Join(", ", keys.Take(4)) + (keys.Count > 4 ? ", ..." : "");
            var parts = new List<string>();
            if (onlyImport.Count > 0)
            {
                parts.Add(onlyImport.Count + " row(s) the import writes are absent from the file: " + ListText(onlyImport));
            }

            if (onlyFile.Count > 0)
            {
                parts.Add(onlyFile.Count + " row(s) in the file that no importer row or override produces: " + ListText(onlyFile));
            }

            if (changed.Count > 0)
            {
                parts.Add(changed.Count + " row(s) changed: " + ListText(changed));
            }

            return string.Join("; ", parts);
        }

        if (check)
        {
            foreach ((string path, string contents) in outputs)
            {
                string? committed = ReadCommitted(path);
                if (committed == null)
                {
                    ImportBaseMembersSources.Fail(path.Substring(sources.Root.Length + 1) + " is missing; run: " + ToolCommon.CommandLine("import-base-members"));
                }

                if (committed != contents)
                {
                    ImportBaseMembersSources.Fail(path.Substring(sources.Root.Length + 1) + " differs from the import (" +
                        Drift(committed, contents, path == sources.OutPath ? 4 : 3) +
                        "); run: " + ToolCommon.CommandLine("import-base-members"));
                }

                Console.Write("check: " + path.Substring(sources.Root.Length + 1) + " is byte-identical to the import\n");
            }
        }
        else
        {
            foreach ((string path, string contents) in outputs)
            {
                Publish(path, contents);
            }
        }

        return 0;
    }
}
