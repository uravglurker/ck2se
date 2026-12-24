using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class GenOverrideTable
{
    private static readonly HashSet<string> ArmDispatch = new(StringComparer.Ordinal)
    {
        "trigger_switch", "effect_switch", "both",
    };

    private sealed class RowEntry
    {
        public string Key = "";
        public long Trigger;
        public long Effect;
    }

    private sealed class Built
    {
        public string Text = "";
        public int Total;
        public int Resolved;
        public int FailedClosed;
        public int OverwrittenTrigger;
        public int OverwrittenEffect;
    }

    private static void Fail(string message)
    {
        throw new ToolException("gen-override-table: " + message);
    }

    private static List<Dictionary<string, string>> ParseCsv(string text)
    {
        string[] lines = text.Replace("\r\n", "\n").Trim().Split('\n');
        string[] header = lines[0].Split(',');
        return lines.Skip(1).Select(line =>
        {
            string[] fields = line.Split(',');
            var row = new Dictionary<string, string>(StringComparer.Ordinal);
            for (int index = 0; index < header.Length; index += 1)
            {
                row[header[index]] = index < fields.Length ? fields[index] : "";
            }

            return row;
        }).ToList();
    }

    private static string Get(Dictionary<string, string> row, string column)
    {
        return row.TryGetValue(column, out string? value) ? value : "";
    }

    private static Dictionary<string, Dictionary<long, bool>> LoadFactoryArms(string armsPath)
    {
        if (!File.Exists(armsPath))
        {
            Fail($"missing factory-arms census {armsPath}; run the analysis step that derives it");
        }

        string source = ToolCommon.ReadText(armsPath);
        var factories = new Dictionary<string, Dictionary<long, bool>>(StringComparer.Ordinal)
        {
            ["trigger"] = new Dictionary<long, bool>(),
            ["effect"] = new Dictionary<long, bool>(),
        };
        foreach (Dictionary<string, string> row in ParseCsv(source))
        {
            string factory = Get(row, "factory").Trim();
            if (!factories.TryGetValue(factory, out Dictionary<long, bool>? arms))
            {
                Fail($"factory-arms.csv: unknown factory \"{factory}\"");
            }

            string tokenText = Get(row, "token_id").Trim();
            if (!Regex.IsMatch(tokenText, "^[0-9]+$"))
            {
                Fail($"factory-arms.csv: token_id \"{tokenText}\" is not an integer");
            }

            string overwrites = Get(row, "overwrites").Trim();
            if (overwrites != "0" && overwrites != "1")
            {
                Fail($"factory-arms.csv: overwrites \"{overwrites}\" is not 0 or 1");
            }

            double tokenNumber = ToolCommon.JsNumber(tokenText);
            long token = (long)tokenNumber;
            if (arms!.ContainsKey(token))
            {
                Fail($"factory-arms.csv: duplicate {factory} token {token}");
            }

            arms[token] = overwrites == "1";
        }

        foreach (KeyValuePair<string, Dictionary<long, bool>> pair in factories)
        {
            if (pair.Value.Count == 0)
            {
                Fail($"factory-arms.csv has no {pair.Key} rows");
            }
        }

        return factories;
    }

    private static Built Build(string root)
    {
        string dispatchPath = Path.Combine(root, "ck2net", "gen", "census", "key-dispatch.csv");
        string vtablePath = Path.Combine(root, "ck2net", "gen", "census", "vtable-classes.csv");
        string manifestPath = Path.Combine(root, "ck2al", "gen", "out", "ck2al-manifest.csv");
        string armsPath = Path.Combine(root, "ck2net", "gen", "census", "factory-arms.csv");

        var manifest = new Dictionary<string, long>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in ParseCsv(ToolCommon.ReadText(manifestPath)))
        {
            string entry = Get(row, "entry").Trim().ToLowerInvariant();
            if (!Regex.IsMatch(entry, "^0x[0-9a-f]+$"))
            {
                continue;
            }

            manifest[entry] = (long)ToolCommon.JsNumber(Get(row, "id"));
        }

        var ctorToVtables = new Dictionary<string, HashSet<string>>(StringComparer.Ordinal);
        foreach (Dictionary<string, string> row in ParseCsv(ToolCommon.ReadText(vtablePath)))
        {
            string vtable = Get(row, "vtable").Trim().ToLowerInvariant();
            foreach (string rawCtor in Get(row, "storing_ctor_functions").Split('|'))
            {
                string key = rawCtor.Trim().ToLowerInvariant();
                if (key == "")
                {
                    continue;
                }

                if (!ctorToVtables.TryGetValue(key, out HashSet<string>? set))
                {
                    set = new HashSet<string>(StringComparer.Ordinal);
                    ctorToVtables[key] = set;
                }

                set.Add(vtable);
            }
        }

        Dictionary<string, Dictionary<long, bool>> factoryArms = LoadFactoryArms(armsPath);
        Dictionary<long, bool> triggerArms = factoryArms["trigger"];
        Dictionary<long, bool> effectArms = factoryArms["effect"];

        long ClassIdOfCtor(string ctor)
        {
            string key = ctor.Trim().ToLowerInvariant();
            if (key == "")
            {
                return 0;
            }

            if (!ctorToVtables.TryGetValue(key, out HashSet<string>? vtables) || vtables.Count != 1)
            {
                return 0;
            }

            string vtable = vtables.First();
            return manifest.TryGetValue(vtable, out long id) ? id : 0;
        }

        long ArmClass(Dictionary<long, bool> arms, string label, Dictionary<string, string> row)
        {
            string tokenText = Get(row, "token_id").Trim();
            if (!Regex.IsMatch(tokenText, "^[0-9]+$"))
            {
                Fail(label + " " + Get(row, "key") + ": no token_id in key-dispatch.csv");
            }

            double tokenNumber = ToolCommon.JsNumber(tokenText);
            long token = (long)tokenNumber;
            if (!arms.TryGetValue(token, out bool overwrite))
            {
                Fail(label + " " + Get(row, "key") + ": case 0x" + token.ToString("x") + " is absent from factory-arms.csv");
            }

            if (overwrite)
            {
                return 0;
            }

            return ClassIdOfCtor(Get(row, "stub_ctor"));
        }

        bool ArmOverwrites(Dictionary<long, bool> arms, Dictionary<string, string> row)
        {
            string tokenText = Get(row, "token_id").Trim();
            if (!Regex.IsMatch(tokenText, "^[0-9]+$"))
            {
                return false;
            }

            return arms.TryGetValue((long)ToolCommon.JsNumber(tokenText), out bool value) && value;
        }

        var rows = new Dictionary<string, RowEntry>(StringComparer.Ordinal);
        var order = new List<string>();
        int overwrittenTrigger = 0;
        int overwrittenEffect = 0;
        foreach (Dictionary<string, string> row in ParseCsv(ToolCommon.ReadText(dispatchPath)))
        {
            string dispatch = Get(row, "dispatch").Trim();
            if (!ArmDispatch.Contains(dispatch))
            {
                continue;
            }

            string key = Get(row, "key").Trim();
            if (!Regex.IsMatch(key, "^[a-z0-9_.]+$"))
            {
                Fail($"key \"{key}\" is not a bare script word");
            }

            long trigger = 0;
            long effect = 0;
            if (dispatch == "trigger_switch" || dispatch == "both")
            {
                if (ArmOverwrites(triggerArms, row))
                {
                    ++overwrittenTrigger;
                }

                trigger = ArmClass(triggerArms, "trigger", row);
            }

            if (dispatch == "effect_switch")
            {
                if (ArmOverwrites(effectArms, row))
                {
                    ++overwrittenEffect;
                }

                effect = ArmClass(effectArms, "effect", row);
            }

            if (rows.TryGetValue(key, out RowEntry? existing))
            {
                if (existing.Trigger == 0)
                {
                    existing.Trigger = trigger;
                }

                if (existing.Effect == 0)
                {
                    existing.Effect = effect;
                }

                continue;
            }

            rows[key] = new RowEntry { Key = key, Trigger = trigger, Effect = effect };
            order.Add(key);
        }

        List<RowEntry> sorted = order.Select(key => rows[key])
            .OrderBy(row => row.Key, StringComparer.Ordinal).ToList();
        int resolvedRows = sorted.Count(row => row.Trigger != 0 || row.Effect != 0);
        string body = string.Join("\n", sorted.Select(row => $"    {{\"{row.Key}\", {row.Trigger}u, {row.Effect}u}},"));
        var builder = new StringBuilder();
        builder.Append("// Generated by " + ToolCommon.CommandLine("gen-override-table") + " from ck2net/gen/census/key-dispatch.csv and factory-arms.csv; do not edit.\n");
        builder.Append("// Key -> the class vtable (as a CK2AL id) its trigger and effect arms build; 0 unresolved.\n");
        builder.Append("// An arm that writes a PTR_FUN vtable after its ctor is a derived-class overwrite the stub_ctor\n");
        builder.Append("// join cannot name, so it is 0 (fail closed). Sorted by key (ASCII); " + sorted.Count + " keys,\n");
        builder.Append("// " + resolvedRows + " with at least one class id.\n");
        builder.Append("#ifndef CK2NET_OVERRIDE_TABLE_H\n");
        builder.Append("#define CK2NET_OVERRIDE_TABLE_H\n");
        builder.Append("\n");
        builder.Append("namespace ck2net\n");
        builder.Append("{\n");
        builder.Append("struct OverrideClassRow\n");
        builder.Append("{\n");
        builder.Append("    const char* key;\n");
        builder.Append("    unsigned int triggerClassId;\n");
        builder.Append("    unsigned int effectClassId;\n");
        builder.Append("};\n");
        builder.Append("\n");
        builder.Append("inline constexpr OverrideClassRow kOverrideClasses[] = {\n");
        builder.Append(body);
        builder.Append("\n");
        builder.Append("};\n");
        builder.Append("inline constexpr int kOverrideClassCount =\n");
        builder.Append("    static_cast<int>(sizeof(kOverrideClasses) / sizeof(kOverrideClasses[0]));\n");
        builder.Append("\n");
        builder.Append("} // namespace ck2net\n");
        builder.Append("\n");
        builder.Append("#endif // CK2NET_OVERRIDE_TABLE_H\n");
        return new Built
        {
            Text = builder.ToString(),
            Total = sorted.Count,
            Resolved = resolvedRows,
            FailedClosed = sorted.Count - resolvedRows,
            OverwrittenTrigger = overwrittenTrigger,
            OverwrittenEffect = overwrittenEffect,
        };
    }

    public static int Run(string root, string[] flags)
    {
        string outPath = Path.Combine(root, "ck2net", "Host", "native", "ck2net_override_table.h");
        Built generated = Build(root);
        if (flags.Contains("--check"))
        {
            if (!File.Exists(outPath))
            {
                Console.Error.WriteLine($"missing {outPath}; run: {ToolCommon.CommandLine("gen-override-table")}");
                return 1;
            }

            string committed = ToolCommon.ReadText(outPath);
            if (committed != generated.Text)
            {
                Console.Error.WriteLine("ck2net_override_table.h does not match the census; run: " + ToolCommon.CommandLine("gen-override-table"));
                return 1;
            }

            Console.WriteLine("ck2net_override_table.h matches the census (" + generated.Total + " keys, " +
                              generated.Resolved + " resolved, " + generated.FailedClosed + " fail closed; " +
                              generated.OverwrittenTrigger + " trigger and " + generated.OverwrittenEffect +
                              " effect overwritten arms omitted)");
            return 0;
        }

        ToolCommon.WriteText(outPath, generated.Text);
        Console.WriteLine($"wrote {outPath} ({generated.Total} keys, {generated.Resolved} resolved, {generated.FailedClosed} fail closed; {generated.OverwrittenTrigger} trigger and {generated.OverwrittenEffect} effect overwritten arms omitted)");
        return 0;
    }
}
