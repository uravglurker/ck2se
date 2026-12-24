using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.IO;
using System.Linq;
using System.Text;

namespace Ck2se.Tools;

public static class CheckBaseCoverage
{
    private static readonly string[] Categories = { "block-shaped", "no handler read", "composite", "relationship", "not a field" };

    private sealed class Item
    {
        public string Source = "";
        public string Group = "";
        public string Klass = "";
        public string Key = "";
    }

    private sealed class Bucket
    {
        public string Group = "";
        public string Klass = "";
        public List<string> Keys = new();
    }

    [DoesNotReturn]
    private static void Fail(string message)
    {
        throw new ToolException("check-base-coverage: " + message);
    }

    private static List<Dictionary<string, string>> ParseCsv(string text)
    {
        var rows = new List<List<string>>();
        var lines = new List<int>();
        var row = new List<string>();
        var field = new StringBuilder();
        bool quoted = false;
        int line = 1;
        int rowLine = 1;
        void PushRow()
        {
            row.Add(field.ToString());
            field.Clear();
            if (row.Any(value => value.Trim() != ""))
            {
                rows.Add(row.ToList());
                lines.Add(rowLine);
            }

            row.Clear();
        }

        for (int i = 0; i < text.Length; i += 1)
        {
            char c = text[i];
            if (quoted)
            {
                if (c == '"')
                {
                    if (i + 1 < text.Length && text[i + 1] == '"')
                    {
                        field.Append('"');
                        i += 1;
                    }
                    else
                    {
                        quoted = false;
                    }
                }
                else
                {
                    if (c == '\n')
                    {
                        line += 1;
                    }

                    field.Append(c);
                }

                continue;
            }

            if (c == '"')
            {
                quoted = true;
                continue;
            }

            if (c == ',')
            {
                row.Add(field.ToString());
                field.Clear();
                continue;
            }

            if (c == '\n')
            {
                PushRow();
                line += 1;
                rowLine = line;
                continue;
            }

            if (c == '\r')
            {
                continue;
            }

            field.Append(c);
        }

        if (field.Length > 0 || row.Count > 0)
        {
            PushRow();
        }

        if (quoted)
        {
            Fail("unterminated quoted field");
        }

        if (rows.Count == 0)
        {
            return new List<Dictionary<string, string>>();
        }

        List<string> header = rows[0];
        rows.RemoveAt(0);
        lines.RemoveAt(0);
        return rows.Select((values, index) =>
        {
            var record = new Dictionary<string, string>(StringComparer.Ordinal)
            {
                ["#line"] = lines[index].ToString(),
            };
            for (int column = 0; column < header.Count; column += 1)
            {
                record[header[column]] = column < values.Count ? values[column] : "";
            }

            return record;
        }).ToList();
    }

    private static string Text(Dictionary<string, string> row, string column)
    {
        return row.TryGetValue(column, out string? value) ? value.Trim() : "";
    }

    private static List<Dictionary<string, string>> Load(string root, string path, string label)
    {
        if (!File.Exists(path))
        {
            Fail("missing " + label + " (" + Path.GetRelativePath(root, path) + "): run the miner first");
        }

        List<Dictionary<string, string>> rows = ParseCsv(ToolCommon.ReadText(path));
        if (rows.Count == 0)
        {
            Fail(label + " has no data rows");
        }

        return rows;
    }

    private static string IdOf(Item item)
    {
        return item.Source == "runtime"
            ? "runtime\0" + item.Key
            : "content\0" + item.Group + "\0" + item.Key;
    }

    public static int Run(string root, string[] flags)
    {
        _ = flags;
        string dispatchPath = Path.Combine(root, "ck2net", "gen", "census", "key-dispatch.csv");
        string contentPath = Path.Combine(root, "ck2net", "gen", "census", "content-fields-2026-11-30.csv");
        string membersPath = Path.Combine(root, "ck2net", "gen", "base", "members.csv");
        string basesPath = Path.Combine(root, "ck2net", "gen", "base", "bases.csv");
        string exemptionsPath = Path.Combine(root, "ck2net", "gen", "base", "exemptions.csv");

        List<Dictionary<string, string>> dispatch = Load(root, dispatchPath, "ck2net/gen/census/key-dispatch.csv");
        List<Dictionary<string, string>> content = Load(root, contentPath, "ck2net/gen/census/content-fields-2026-11-30.csv");
        List<Dictionary<string, string>> bases = Load(root, basesPath, "ck2net/gen/base/bases.csv");
        List<Dictionary<string, string>> members = Load(root, membersPath, "ck2net/gen/base/members.csv");

        var entityOfKind = new Dictionary<string, string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in bases)
        {
            string kind = Text(row, "content_kind");
            if (kind != "")
            {
                entityOfKind[kind] = Text(row, "entity");
            }
        }

        var items = new List<Item>();
        foreach (Dictionary<string, string> row in dispatch)
        {
            string key = Text(row, "key");
            if (key == "")
            {
                Fail("ck2net/gen/census/key-dispatch.csv row " + row["#line"] + ": empty key");
            }

            items.Add(new Item
            {
                Source = "runtime",
                Group = Text(row, "group"),
                Klass = Text(row, "class_name"),
                Key = key,
            });
        }

        foreach (Dictionary<string, string> row in content)
        {
            string key = Text(row, "key");
            if (key == "")
            {
                continue;
            }

            string kind = Text(row, "kind");
            if (!entityOfKind.ContainsKey(kind))
            {
                Fail("ck2net/gen/census/content-fields-2026-11-30.csv row " + row["#line"] +
                     ": kind '" + kind + "' has no content_kind in ck2net/gen/base/bases.csv");
            }

            items.Add(new Item
            {
                Source = "content",
                Group = kind,
                Klass = Text(row, "handler"),
                Key = key,
            });
        }

        int keys = items.Count(item => item.Source == "runtime");
        int fields = items.Count - keys;

        var coveredRuntime = new HashSet<string>(StringComparer.Ordinal);
        var coveredContent = new HashSet<string>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in members)
        {
            string script = Text(row, "script");
            if (script == "" || Text(row, "member") == "" || Text(row, "status") == "exempt")
            {
                continue;
            }

            string source = Text(row, "source");
            if (source == "runtime" || source == "link" || source == "shared")
            {
                coveredRuntime.Add(script);
            }
            else if (source == "content")
            {
                string entity = Text(row, "entity");
                foreach (string part in script.Split('|'))
                {
                    if (part != "")
                    {
                        coveredContent.Add(entity + "\0" + part);
                    }
                }
            }
        }

        bool CoveredId(Item item)
        {
            if (item.Source == "runtime")
            {
                return coveredRuntime.Contains(item.Key);
            }

            return entityOfKind.TryGetValue(item.Group, out string? entity) &&
                   coveredContent.Contains(entity + "\0" + item.Key);
        }

        if (!File.Exists(exemptionsPath))
        {
            Fail("missing ck2net/gen/base/exemptions.csv: the exemption work queue");
        }

        List<Dictionary<string, string>> exemptionRows = ParseCsv(ToolCommon.ReadText(exemptionsPath));
        var failures = new List<string>();
        var exempt = new Dictionary<string, Dictionary<string, string>>(StringComparer.Ordinal);
        var exemptOrder = new List<string>();
        foreach (Dictionary<string, string> row in exemptionRows)
        {
            string where = "ck2net/gen/base/exemptions.csv row " + row["#line"];
            string source = Text(row, "source");
            string group = Text(row, "group");
            string key = Text(row, "key");
            string category = Text(row, "category");
            string reason = Text(row, "reason");
            if (source != "runtime" && source != "content")
            {
                failures.Add(where + ": source '" + source + "' is not runtime or content");
                continue;
            }

            if (key == "")
            {
                failures.Add(where + ": empty key");
                continue;
            }

            if (!Categories.Contains(category))
            {
                failures.Add(where + ": category '" + category + "' is not one of " + string.Join(", ", Categories));
                continue;
            }

            if (reason == "")
            {
                failures.Add(where + ": blank reason for " + source + "/" + group + "/" + key);
                continue;
            }

            string id = source == "runtime"
                ? "runtime\0" + key
                : "content\0" + group + "\0" + key;
            if (exempt.ContainsKey(id))
            {
                failures.Add(where + ": duplicate exemption for " + source + "/" + group + "/" + key);
                continue;
            }

            exempt[id] = row;
            exemptOrder.Add(id);
        }

        int covered = 0;
        int exemptCount = 0;
        int missingCount = 0;
        var missing = new List<Item>();
        var allIds = new HashSet<string>(items.Select(IdOf), StringComparer.Ordinal);
        var coveredIds = new HashSet<string>(StringComparer.Ordinal);
        foreach (Item item in items)
        {
            string id = IdOf(item);
            if (CoveredId(item))
            {
                covered += 1;
                coveredIds.Add(id);
                continue;
            }

            if (exempt.ContainsKey(id))
            {
                exemptCount += 1;
                continue;
            }

            missingCount += 1;
            missing.Add(item);
        }

        foreach (string id in exemptOrder)
        {
            Dictionary<string, string> row = exempt[id];
            if (!allIds.Contains(id))
            {
                failures.Add("ck2net/gen/base/exemptions.csv row " + row["#line"] +
                             ": names no key or field in the corpus (" + id.Replace("\0", "/") + ")");
            }
            else if (coveredIds.Contains(id))
            {
                failures.Add("ck2net/gen/base/exemptions.csv row " + row["#line"] +
                             ": stale exemption, " + id.Replace("\0", "/") + " already has a member");
            }
        }

        string summary = "base coverage: " + items.Count + " items (" + keys + " keys, " + fields +
                         " fields): covered " + covered + ", exempt " + exemptCount + ", missing " + missingCount;
        Console.WriteLine(summary);
        List<Dictionary<string, string>> placeholders = members.Where(row => Text(row, "set") == "do").ToList();
        Console.WriteLine("setters: " + members.Count(row => Text(row, "set") != "") +
                          " attributed (" + members.Count(row => Text(row, "set") == "raw") +
                          " raw stores, " + members.Count(row => Text(row, "set") == "call") +
                          " engine mutators, " + placeholders.Count + " writer-unproved Do placeholders, " +
                          members.Count(row => Text(row, "set") == "refuse") + " refusals)");
        foreach (Dictionary<string, string> row in placeholders)
        {
            Console.WriteLine("  placeholder: " + Text(row, "base") + "." + Text(row, "member") +
                              " (" + Text(row, "script") + ") - writer unproved, Do placeholder");
        }

        if (missing.Count > 0)
        {
            var groups = new Dictionary<string, Bucket>(StringComparer.Ordinal);
            var groupOrder = new List<string>();
            foreach (Item item in missing)
            {
                string group = item.Group == "" ? "(no group)" : item.Group;
                string klass = item.Klass == "" ? "(no class)" : item.Klass;
                string id = group + "\0" + klass;
                if (!groups.TryGetValue(id, out Bucket? bucket))
                {
                    bucket = new Bucket { Group = group, Klass = klass };
                    groups[id] = bucket;
                    groupOrder.Add(id);
                }

                bucket.Keys.Add(item.Key);
            }

            List<Bucket> ordered = groupOrder.Select(id => groups[id]).ToList();
            ordered.Sort((a, b) =>
            {
                int groupCompare = string.CompareOrdinal(a.Group, b.Group);
                if (groupCompare != 0)
                {
                    return groupCompare < 0 ? -1 : 1;
                }

                int klassCompare = string.CompareOrdinal(a.Klass, b.Klass);
                return klassCompare < 0 ? -1 : klassCompare > 0 ? 1 : 0;
            });
            Console.Error.WriteLine("missing keys (" + missing.Count + "):");
            foreach (Bucket bucket in ordered)
            {
                Console.Error.WriteLine("  " + bucket.Group + " / " + bucket.Klass + " (" + bucket.Keys.Count + ")");
                foreach (string key in bucket.Keys.OrderBy(key => key, StringComparer.Ordinal))
                {
                    Console.Error.WriteLine("    " + key);
                }
            }
        }

        foreach (string failure in failures)
        {
            Console.Error.WriteLine(failure);
        }

        return failures.Count > 0 || missing.Count > 0 ? 1 : 0;
    }
}
