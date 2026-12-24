using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class GenScopeLinks
{
    private static readonly (string Name, long Value)[] Slots =
    {
        ("none", 0), ("character", 1), ("object", 2), ("province", 3), ("bloodline", 4),
    };

    private static readonly (string Name, long Value)[] Kinds =
    {
        ("none", 0), ("character", 1), ("title", 2), ("province", 3), ("bloodline", 4), ("object", 5),
    };

    private static readonly HashSet<string> Bases = new(StringComparer.Ordinal) { "body", "inferred" };

    private static readonly Dictionary<string, (string Slot, string Kind)> Derived = new(StringComparer.Ordinal)
    {
        ["character"] = ("character", "character"),
        ["title"] = ("object", "title"),
        ["province"] = ("province", "province"),
        ["context"] = ("character", "character"),
        ["bloodline"] = ("bloodline", "bloodline"),
        ["object"] = ("object", "object"),
    };

    private sealed class Entry
    {
        public string Key = "";
        public long Id;
        public long Slot;
        public long Kind;
        public string Basis = "none";
        public bool Settled;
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

    private static long SlotOf(string name)
    {
        foreach ((string key, long value) in Slots)
        {
            if (key == name)
            {
                return value;
            }
        }

        throw new ToolException($"unknown slot {name}");
    }

    private static long KindOf(string name)
    {
        foreach ((string key, long value) in Kinds)
        {
            if (key == name)
            {
                return value;
            }
        }

        throw new ToolException($"unknown kind {name}");
    }

    private static string Build(string csvText)
    {
        List<Dictionary<string, string>> rows = ParseCsv(csvText)
            .Where(row => Get(row, "dispatch") == "nav-switch").ToList();
        if (rows.Count != 164)
        {
            throw new ToolException($"expected 164 nav-switch rows, the census has {rows.Count}");
        }

        List<Dictionary<string, string>> named = rows.Where(row => !Get(row, "key").StartsWith("(", StringComparison.Ordinal)).ToList();
        List<Dictionary<string, string>> unnamed = rows.Where(row => Get(row, "key").StartsWith("(", StringComparison.Ordinal)).ToList();
        if (unnamed.Count != 1)
        {
            throw new ToolException($"expected exactly one unnamed row, found {unnamed.Count}");
        }

        var entries = named.Select(row =>
        {
            string kind = Get(row, "kind");
            (string Slot, string Kind) derived = Derived.TryGetValue(kind, out (string Slot, string Kind) value)
                ? value
                : ("none", "none");
            double id = ToolCommon.JsNumber(Get(row, "token_id"));
            if (!ToolCommon.IsInteger(id) || id <= 0)
            {
                throw new ToolException($"row '{Get(row, "key")}' has no usable token id");
            }

            return new Entry
            {
                Key = Get(row, "key"),
                Id = (long)id,
                Slot = SlotOf(derived.Slot),
                Kind = KindOf(derived.Kind),
                Basis = Bases.Contains(Get(row, "kind_basis")) ? Get(row, "kind_basis") : "none",
                Settled = Derived.ContainsKey(kind) && Get(row, "kind_basis") == "body",
            };
        }).ToList();

        entries.Sort((a, b) => string.CompareOrdinal(a.Key, b.Key));
        for (int index = 1; index < entries.Count; index += 1)
        {
            if (entries[index].Key == entries[index - 1].Key)
            {
                throw new ToolException($"duplicate key '{entries[index].Key}' in the census");
            }
        }

        int settled = entries.Count(entry => entry.Settled);
        int inferred = entries.Count(entry => entry.Basis == "inferred");
        int unknown = entries.Count(entry => entry.Basis == "none");
        string digest = ToolCommon.Sha256Hex(csvText);

        string body = string.Join("\n", entries.Select(entry =>
        {
            string slot = Slots.First(pair => pair.Value == entry.Slot).Name;
            string kind = Kinds.First(pair => pair.Value == entry.Kind).Name;
            string slotName = slot == "none" ? "kSlotNone" : "kSlot" + char.ToUpperInvariant(slot[0]) + slot.Substring(1);
            string kindName = kind == "none" ? "kKindNone" : "kKind" + char.ToUpperInvariant(kind[0]) + kind.Substring(1);
            string basisName = "kRowBasis" + char.ToUpperInvariant(entry.Basis[0]) + entry.Basis.Substring(1);
            return $"    {{\"{entry.Key}\", {entry.Id}, {basisName}, {slotName}, {kindName}}},";
        }));

        var builder = new StringBuilder();
        builder.Append("// GENERATED FILE - do not edit. Regenerate with: " + ToolCommon.CommandLine("gen-scope-links") + "\n");
        builder.Append("//\n");
        builder.Append("// Source: ck2net/gen/census/scope-links-2026-11-30.csv\n");
        builder.Append($"//   sha256 {digest}; nav-switch rows {rows.Count}, named {entries.Count}.\n");
        builder.Append($"//   kind from the arm {settled}, inferred {inferred}, unsettled {unknown}.\n");
        builder.Append("//\n");
        builder.Append("// Each id has an arm in FUN_1406db670 (ck2al id 12833). Only a kRowBasisBody row reaches\n");
        builder.Append("// the engine: a wrong kind returns a wrong non-null handle, so an arm nobody read is\n");
        builder.Append("// refused. A kRowBasisNone row answers -1; its reason is the census note column.\n");
        builder.Append("\n");
        builder.Append("#ifndef CK2NET_SCOPE_LINK_TABLE_H\n");
        builder.Append("#define CK2NET_SCOPE_LINK_TABLE_H\n");
        builder.Append("\n");
        builder.Append("#include <cstdint>\n");
        builder.Append("\n");
        builder.Append("namespace ck2net\n");
        builder.Append("{\n");
        builder.Append("    // The out-context field a settled kind is read from.\n");
        builder.Append("    enum ScopeLinkSlot : std::uint8_t\n");
        builder.Append("    {\n");
        builder.Append("        kSlotNone = 0,      // not settled: never read\n");
        builder.Append("        kSlotCharacter = 1, // out + 0x48\n");
        builder.Append("        kSlotObject = 2,    // out + 0x60\n");
        builder.Append("        kSlotProvince = 3,  // out + 0x14, only with the + 0x10 marker\n");
        builder.Append("        kSlotBloodline = 4, // out + 0x34\n");
        builder.Append("    };\n");
        builder.Append("\n");
        builder.Append("    // The handle kind reported to the caller (docs/ABI.md entry 17).\n");
        builder.Append("    enum ScopeLinkKind : std::uint8_t\n");
        builder.Append("    {\n");
        builder.Append("        kKindNone = 0,\n");
        builder.Append("        kKindCharacter = 1,\n");
        builder.Append("        kKindTitle = 2,\n");
        builder.Append("        kKindProvince = 3,\n");
        builder.Append("        kKindBloodline = 4,\n");
        builder.Append("        kKindObject = 5,\n");
        builder.Append("    };\n");
        builder.Append("\n");
        builder.Append("    // Only Body is proof; Inferred reads the census slot back as a kind, so it is refused.\n");
        builder.Append("    enum ScopeLinkBasis : std::uint8_t\n");
        builder.Append("    {\n");
        builder.Append("        kRowBasisNone = 0,\n");
        builder.Append("        kRowBasisBody = 1,\n");
        builder.Append("        kRowBasisInferred = 2,\n");
        builder.Append("    };\n");
        builder.Append("\n");
        builder.Append("    struct ScopeLinkRow\n");
        builder.Append("    {\n");
        builder.Append("        const char* key;\n");
        builder.Append("        std::int32_t id;\n");
        builder.Append("        std::uint8_t basis;\n");
        builder.Append("        std::uint8_t slot;\n");
        builder.Append("        std::uint8_t kind;\n");
        builder.Append("    };\n");
        builder.Append("\n");
        builder.Append($"    constexpr int kScopeLinkNavIds = {rows.Count};\n");
        builder.Append($"    constexpr int kScopeLinkRowCount = {entries.Count};\n");
        builder.Append($"    constexpr int kScopeLinkSettledCount = {settled};\n");
        builder.Append($"    constexpr int kScopeLinkInferredCount = {inferred};\n");
        builder.Append("\n");
        builder.Append("    constexpr ScopeLinkRow kScopeLinkRows[kScopeLinkRowCount] = {\n");
        builder.Append(body);
        builder.Append("\n");
        builder.Append("};\n");
        builder.Append("}\n");
        builder.Append("\n");
        builder.Append("#endif // CK2NET_SCOPE_LINK_TABLE_H\n");
        return builder.ToString();
    }

    public static int Run(string root, string[] flags)
    {
        string csvPath = Path.Combine(root, "ck2net", "gen", "census", "scope-links-2026-11-30.csv");
        string outPath = Path.Combine(root, "ck2net", "Host", "native", "ck2net_scope_link_table.h");
        string csvText = ToolCommon.ReadText(csvPath);
        string generated = Build(csvText);

        if (flags.Contains("--check"))
        {
            if (!File.Exists(outPath))
            {
                Console.Error.WriteLine($"missing {outPath}; run: {ToolCommon.CommandLine("gen-scope-links")}");
                return 1;
            }

            string committed = ToolCommon.ReadText(outPath);
            if (committed != generated)
            {
                Console.Error.WriteLine("ck2net_scope_link_table.h does not match the census; run: " + ToolCommon.CommandLine("gen-scope-links"));
                return 1;
            }

            Console.WriteLine("ck2net_scope_link_table.h matches the census");
            return 0;
        }

        ToolCommon.WriteText(outPath, generated);
        Console.WriteLine($"wrote {outPath}");
        return 0;
    }
}
