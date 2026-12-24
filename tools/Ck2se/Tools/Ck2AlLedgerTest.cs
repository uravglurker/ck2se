using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class Ck2AlLedgerTest
{
    // Generator-level proofs: runs the generator on copies of the tracked inputs in a temp tree; the committed
    // dist is never touched. Game-required: the generator parses the CK2 3.3.3 executable, passed as the first
    // argument or through CK2_GAME_EXE.

    private sealed class LedgerTestRow
    {
        public long Id;
        public string Band = "";
        public string Kind = "";
        public string Symbol = "";
        public string Address = "";
    }

    private sealed class ManifestTestRow
    {
        public long Id;
        public string Entry = "";
        public string Rva = "";
        public string Name = "";
        public string Kind = "";
    }

    private const string ExpectedBinSha = "3937b8ba295ffb4f0877d203819bca6658edb024a7381ae7933060336a1a21b9";

    private static int checks;
    private static int failures;
    private static string executable = "";
    private static string repoRoot = "";
    private static TextWriter output = Console.Out;

    private static void Check(bool condition, string label, string? detail = null)
    {
        checks += 1;
        if (condition)
        {
            output.WriteLine($"  PASS {label}");
        }
        else
        {
            failures += 1;
            output.WriteLine($"  FAIL {label}" + (string.IsNullOrEmpty(detail) ? "" : $" - {detail}"));
        }
    }

    private static string GenDir()
    {
        return Path.Combine(repoRoot, "ck2al", "gen");
    }

    private static string FreshTree()
    {
        string tree = Directory.CreateTempSubdirectory("ck2al-ledger-").FullName;
        Directory.CreateDirectory(Path.Combine(tree, "ck2al", "gen"));
        Directory.CreateDirectory(Path.Combine(tree, "ck2net", "gen", "census"));
        string gen = GenDir();
        File.Copy(Path.Combine(gen, "globals.csv"), Path.Combine(tree, "ck2al", "gen", "globals.csv"));
        File.Copy(Path.Combine(gen, "ledger.csv"), Path.Combine(tree, "ck2al", "gen", "ledger.csv"));
        File.Copy(Path.Combine(gen, "names.csv"), Path.Combine(tree, "ck2al", "gen", "names.csv"));
        File.Copy(Path.Combine(gen, "function-index.csv"), Path.Combine(tree, "ck2al", "gen", "function-index.csv"));
        File.Copy(Path.Combine(repoRoot, "ck2net", "gen", "census", "vtable-classes.csv"),
            Path.Combine(tree, "ck2net", "gen", "census", "vtable-classes.csv"));
        return tree;
    }

    private static (int Code, string Output) RunGeneratorWithFlags(string tree, params string[] extra)
    {
        var stdout = new StringWriter { NewLine = "\n" };
        var stderr = new StringWriter { NewLine = "\n" };
        var args = new List<string> { "--exe", executable };
        args.AddRange(extra);
        int code = Ck2AlGenerate.Run(tree, args.ToArray(), stdout, stderr);
        return (code, stdout.ToString() + stderr.ToString());
    }

    private static (int Code, string Output) RunGenerator(string tree)
    {
        return RunGeneratorWithFlags(tree);
    }

    private static string LedgerPath(string tree)
    {
        return Path.Combine(tree, "ck2al", "gen", "ledger.csv");
    }

    private static string GlobalsPath(string tree)
    {
        return Path.Combine(tree, "ck2al", "gen", "globals.csv");
    }

    private static string NamesPath(string tree)
    {
        return Path.Combine(tree, "ck2al", "gen", "names.csv");
    }

    private static void EditNamesRow(string tree, long id, Action<List<string>> edit)
    {
        string file = NamesPath(tree);
        List<List<string>> parsed = Ck2AlCsv.Parse(ToolCommon.ReadText(file));
        var builder = new StringBuilder();
        builder.Append(Ck2AlCsv.Line(parsed[0]));
        bool found = false;
        for (int i = 1; i < parsed.Count; i += 1)
        {
            List<string> cells = parsed[i];
            if (cells.Count == 1 && cells[0] == "")
            {
                continue;
            }

            if (cells[0] == id.ToString(CultureInfo.InvariantCulture))
            {
                edit(cells);
                found = true;
            }

            builder.Append(Ck2AlCsv.Line(cells));
        }

        if (!found)
        {
            throw new InvalidOperationException($"names row {id} not found");
        }

        ToolCommon.WriteText(file, builder.ToString());
    }

    private static List<List<string>> ParseCsvFile(string file)
    {
        return Ck2AlCsv.Parse(ToolCommon.ReadText(file));
    }

    private static string? CellOf(List<List<string>> table, Dictionary<string, int> columns, long id, string column)
    {
        int idColumn = columns["id"];
        foreach (List<string> row in table.Skip(1))
        {
            if (row.Count > idColumn && row[idColumn] == id.ToString(CultureInfo.InvariantCulture))
            {
                return columns.TryGetValue(column, out int index) ? CellAt(row, index) : null;
            }
        }

        return null;
    }

    private static Dictionary<string, int> HeaderColumns(List<string> header)
    {
        var columns = new Dictionary<string, int>(StringComparer.Ordinal);
        for (int i = 0; i < header.Count; i += 1)
        {
            columns[header[i]] = i;
        }

        return columns;
    }

    private static void AppendGlobal(string tree, string address, string name)
    {
        File.AppendAllText(GlobalsPath(tree), $"{address},{name},synthetic probe\n", Encoding.ASCII);
    }

    private static void ResetGlobals(string tree)
    {
        File.Copy(Path.Combine(GenDir(), "globals.csv"), GlobalsPath(tree), true);
    }

    private static void AppendFunction(string tree, string entry, string name, string section = ".text")
    {
        File.AppendAllText(Path.Combine(tree, "ck2al", "gen", "function-index.csv"),
            $"{entry},{name},16,1,0,0,,,0,0,mined,{section}\n", Encoding.ASCII);
    }

    private static void RemoveVtableRows(string tree, string address)
    {
        string file = Path.Combine(tree, "ck2net", "gen", "census", "vtable-classes.csv");
        string prefix = address.ToLowerInvariant() + ",";
        string[] lines = Regex.Split(ToolCommon.ReadText(file), "\\r?\\n");
        IEnumerable<string> kept = lines.Where(line =>
            !line.ToLowerInvariant().StartsWith(prefix, StringComparison.Ordinal));
        ToolCommon.WriteText(file, string.Join("\n", kept));
    }

    private static long NextId(List<LedgerTestRow> rows, string band)
    {
        long max = band == "function" ? 0 : 199999;
        foreach (LedgerTestRow row in rows)
        {
            if (row.Band == band && row.Id > max)
            {
                max = row.Id;
            }
        }

        return max + 1;
    }

    private static string? CellAt(List<string> cells, int index)
    {
        return index >= 0 && index < cells.Count ? cells[index] : null;
    }

    private static List<LedgerTestRow> LedgerRows(string tree)
    {
        string text = string.Join("\n", Regex.Split(ToolCommon.ReadText(LedgerPath(tree)), "\\r?\\n")
            .Where(line => !line.StartsWith("#", StringComparison.Ordinal)));
        List<List<string>> parsed = Ck2AlCsv.Parse(text);
        var rows = new List<LedgerTestRow>();
        for (int i = 1; i < parsed.Count; i += 1)
        {
            List<string> cells = parsed[i];
            rows.Add(new LedgerTestRow
            {
                Id = (long)ToolCommon.JsNumber(CellAt(cells, 0) ?? ""),
                Band = CellAt(cells, 1) ?? "",
                Kind = CellAt(cells, 2) ?? "",
                Symbol = CellAt(cells, 3) ?? "",
                Address = CellAt(cells, 4) ?? "",
            });
        }

        return rows;
    }

    private static List<ManifestTestRow> ManifestRows(string tree)
    {
        string file = Path.Combine(tree, "ck2al", "gen", "out", "ck2al-manifest.csv");
        List<List<string>> parsed = Ck2AlCsv.Parse(ToolCommon.ReadText(file));
        var rows = new List<ManifestTestRow>();
        for (int i = 1; i < parsed.Count; i += 1)
        {
            List<string> cells = parsed[i];
            rows.Add(new ManifestTestRow
            {
                Id = (long)ToolCommon.JsNumber(CellAt(cells, 0) ?? ""),
                Entry = CellAt(cells, 1) ?? "",
                Rva = CellAt(cells, 2) ?? "",
                Name = CellAt(cells, 3) ?? "",
                Kind = CellAt(cells, 5) ?? "",
            });
        }

        return rows;
    }

    private static string Sha(string file)
    {
        return Convert.ToHexString(SHA256.HashData(File.ReadAllBytes(file))).ToLowerInvariant();
    }

    private static string BinPath(string tree)
    {
        return Path.Combine(tree, "ck2al", "dist", "ck2al-3-3-3-0.bin");
    }

    private static string Tail(string text, int length)
    {
        return text.Length <= length ? text : text.Substring(text.Length - length);
    }

    private static void Scenario(string name, Action<string> body)
    {
        output.WriteLine($"\n[{name}]");
        string tree = FreshTree();
        try
        {
            body(tree);
        }
        finally
        {
            try
            {
                Directory.Delete(tree, true);
            }
            catch (IOException)
            {
            }
            catch (UnauthorizedAccessException)
            {
            }
        }
    }

    public static int Run(string root, string[] flags)
    {
        repoRoot = root;
        output = Console.Out;
        checks = 0;
        failures = 0;

        string? exePath = flags.Length > 0 ? flags[0] : Environment.GetEnvironmentVariable("CK2_GAME_EXE");
        if (string.IsNullOrEmpty(exePath))
        {
            Console.Error.WriteLine("usage: Ck2se.Tools ck2al-ledger-test <CK2game.exe> (or set CK2_GAME_EXE)");
            Console.Error.WriteLine("CK2 3.3.3 is required: the generator parses the game executable.");
            return 1;
        }

        if (!File.Exists(exePath))
        {
            Console.Error.WriteLine($"game executable not found: {exePath}");
            return 1;
        }

        executable = exePath;

        Scenario("one function and one data symbol appended in the same run", tree =>
        {
            // Address order is data-then-function here; an unsorted ledger write emits 202256 before 91617.
            List<LedgerTestRow> before = LedgerRows(tree);
            long expectedFunction = NextId(before, "function");
            long expectedData = NextId(before, "data");
            AppendFunction(tree, "0x140F9A800", "synthetic_func_probe", ".rdata");
            AppendGlobal(tree, "0x140F9A000", "synthetic_mid_probe");

            (int code, string text) first = RunGenerator(tree);
            Check(first.code == 0, "the first run publishes both symbols", Tail(first.text, 400));
            List<LedgerTestRow> rows = LedgerRows(tree);
            bool ascending = true;
            for (int i = 1; i < rows.Count; i += 1)
            {
                if (rows[i].Id <= rows[i - 1].Id)
                {
                    ascending = false;
                }
            }

            Check(ascending, "the written ledger is ascending by id");
            var bySymbol = new Dictionary<string, long>(StringComparer.Ordinal);
            foreach (LedgerTestRow row in rows)
            {
                bySymbol[row.Symbol] = row.Id;
            }

            bool hasFunction = bySymbol.TryGetValue("synthetic_func_probe", out long functionId);
            Check(hasFunction && functionId == expectedFunction,
                $"the new function took {expectedFunction}",
                $"got {(hasFunction ? functionId.ToString() : "undefined")}");
            bool hasData = bySymbol.TryGetValue("synthetic_mid_probe", out long dataId);
            Check(hasData && dataId == expectedData,
                $"the new data symbol took {expectedData}",
                $"got {(hasData ? dataId.ToString() : "undefined")}");
            int funcIndex = rows.FindIndex(row => row.Symbol == "synthetic_func_probe");
            int dataIndex = rows.FindIndex(row => row.Symbol == "synthetic_mid_probe");
            Check(funcIndex > 0 && dataIndex > funcIndex,
                "the function row is written before the data row although its address is higher",
                $"{funcIndex} / {dataIndex}");
            Check(rows[funcIndex].Address.ToLowerInvariant() == "0x140f9a800" &&
                  rows[dataIndex].Address.ToLowerInvariant() == "0x140f9a000",
                "the two addresses are in the opposite order from the ids",
                $"{rows[funcIndex].Address} / {rows[dataIndex].Address}");

            string binBefore = Sha(BinPath(tree));
            string ledgerBefore = Sha(LedgerPath(tree));
            (int code, string text) second = RunGenerator(tree);
            Check(second.code == 0, "the next run reads the ledger it just wrote", Tail(second.text, 400));
            Check(Sha(BinPath(tree)) == binBefore, "the second run's bin is byte-identical");
            Check(Sha(LedgerPath(tree)) == ledgerBefore, "the second run's ledger is byte-identical");

            List<ManifestTestRow> manifest = ManifestRows(tree);
            ManifestTestRow? func = manifest.Find(row => row.Name == "synthetic_func_probe");
            ManifestTestRow? data = manifest.Find(row => row.Name == "synthetic_mid_probe");
            Check(func != null && func.Id == expectedFunction && func.Entry.ToLowerInvariant() == "0x140f9a800",
                "the bin carries the new function at the next function id");
            Check(data != null && data.Id == expectedData && data.Entry.ToLowerInvariant() == "0x140f9a000",
                "the bin carries the new data symbol at the next data id");
            ManifestTestRow? world = manifest.Find(row => row.Name == "world_pointer");
            Check(world != null && world.Id == 202250, "world_pointer kept id 202250");
            ManifestTestRow? title = manifest.Find(row => row.Name == "title_pool");
            Check(title != null && title.Id == 202255, "title_pool kept id 202255");
        });

        Scenario("a symbol corrected at a frozen address", tree =>
        {
            string globals = File.ReadAllText(GlobalsPath(tree), Encoding.ASCII)
                .Replace("0x1413D7110,token_table_base,", "0x1413D7110,token_table_base_renamed,", StringComparison.Ordinal);
            File.WriteAllBytes(GlobalsPath(tree), Encoding.ASCII.GetBytes(globals));
            EditNamesRow(tree, 202245, cells => cells[2] = "token_table_base_renamed");

            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 0, "the rename is accepted", Tail(result.text, 400));
            List<string> renameLines = Regex.Split(result.text, "\\r?\\n")
                .Where(line => line.Contains("[ck2al] rename", StringComparison.Ordinal))
                .ToList();
            Check(renameLines.Count == 1, "exactly one rename line is printed", $"got {renameLines.Count}");
            string line = renameLines.Count > 0 ? renameLines[0] : "";
            Check(line.Contains("202245", StringComparison.Ordinal) &&
                  line.Contains("0x1413D7110", StringComparison.Ordinal) &&
                  line.Contains("token_table_base -> token_table_base_renamed", StringComparison.Ordinal),
                "the line names the id, the address and both symbols", line);
            Check(!result.text.Contains("[ck2al] rekind", StringComparison.Ordinal),
                "a pure rename prints no rekind line");
            LedgerTestRow? row = LedgerRows(tree).Find(item => item.Id == 202245);
            Check(row != null && row.Symbol == "token_table_base_renamed", "the ledger row is updated in place");
            ManifestTestRow? manifest = ManifestRows(tree).Find(item => item.Id == 202245);
            Check(manifest != null && manifest.Name == "token_table_base_renamed" &&
                  manifest.Rva == "0x13D7110", "the id and rva did not change");

            (int code, string text) again = RunGenerator(tree);
            Check(again.code == 0 && !again.text.Contains("rename", StringComparison.Ordinal),
                "a second run is clean and prints no rename line", Tail(again.text, 400));
        });

        Scenario("a kind corrected at a frozen address", tree =>
        {
            // Relabel a vtable slot as a global at the same address: the id and rva must not move.
            RemoveVtableRows(tree, "0x140FF2D40");
            AppendGlobal(tree, "0x140FF2D40", "relabelled_global");

            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 0, "the kind correction is accepted", Tail(result.text, 400));
            List<string> renameLines = Regex.Split(result.text, "\\r?\\n")
                .Where(line => line.Contains("[ck2al] rename", StringComparison.Ordinal))
                .ToList();
            Check(renameLines.Count == 1 &&
                  renameLines[0].Contains("PTR_FUN_140ff2d40 -> relabelled_global", StringComparison.Ordinal),
                "the symbol change is printed", string.Join(" | ", renameLines));
            List<string> rekindLines = Regex.Split(result.text, "\\r?\\n")
                .Where(line => line.Contains("[ck2al] rekind", StringComparison.Ordinal))
                .ToList();
            Check(rekindLines.Count == 1 && rekindLines[0].Contains("200000", StringComparison.Ordinal) &&
                  rekindLines[0].Contains("0x140FF2D40", StringComparison.Ordinal) &&
                  rekindLines[0].Contains("vtable -> global", StringComparison.Ordinal),
                "the kind change is printed", string.Join(" | ", rekindLines));

            LedgerTestRow? row = LedgerRows(tree).Find(item => item.Id == 200000);
            Check(row != null && row.Symbol == "relabelled_global" && row.Kind == "global",
                "the ledger row updates both symbol and kind",
                row is null ? "missing" : $"{row.Symbol}/{row.Kind}");
            ManifestTestRow? manifest = ManifestRows(tree).Find(item => item.Id == 200000);
            Check(manifest != null && manifest.Name == "relabelled_global" && manifest.Kind == "global" &&
                  manifest.Rva == "0xFF2D40", "the manifest and the ledger agree",
                manifest is null ? "missing" : $"{manifest.Name}/{manifest.Kind}/{manifest.Rva}");
        });

        Scenario("a genuine address move is refused", tree =>
        {
            string text = ToolCommon.ReadText(LedgerPath(tree))
                .Replace("202245,data,global,token_table_base,0x1413D7110",
                    "202245,data,global,token_table_base,0x1413D7111", StringComparison.Ordinal);
            ToolCommon.WriteText(LedgerPath(tree), text);
            EditNamesRow(tree, 202245, cells => cells[1] = "0x1413D7111");

            (int code, string output) result = RunGenerator(tree);
            Check(result.code == 1, "the moved ledger address fails the run");
            Check(result.output.Contains("symbol token_table_base moved: id 202245", StringComparison.Ordinal) &&
                  result.output.Contains("0x1413D7111", StringComparison.Ordinal) &&
                  result.output.Contains("0x1413D7110", StringComparison.Ordinal),
                "the refusal names the symbol, the id and both addresses", result.output.Trim());
        });

        Scenario("a duplicated label cannot be attributed to a move", tree =>
        {
            AppendGlobal(tree, "0x141666C98", "dup_probe");
            AppendGlobal(tree, "0x141666CB0", "dup_probe");
            (int code, string text) first = RunGenerator(tree);
            Check(first.code == 0, "two same-named symbols publish", Tail(first.text, 400));
            List<long> ids = LedgerRows(tree).Where(row => row.Symbol == "dup_probe").Select(row => row.Id).ToList();
            Check(ids.Count == 2, "the ledger holds two dup_probe rows");

            ResetGlobals(tree);
            AppendGlobal(tree, "0x141666CC0", "dup_probe");
            (int code, string text) second = RunGenerator(tree);
            Check(second.code == 1, "removing both and adding one fails");
            Check(!second.text.Contains("moved:", StringComparison.Ordinal),
                "it does not claim a specific row moved", second.text.Trim());
            Check(second.text.Contains("dup_probe", StringComparison.Ordinal) &&
                  second.text.Contains("not unique in the ledger", StringComparison.Ordinal),
                "it says the label is not unique", second.text.Trim());
        });

        Scenario("a unique symbol move is named", tree =>
        {
            AppendGlobal(tree, "0x141666C98", "solo_probe");
            (int code, string text) first = RunGenerator(tree);
            Check(first.code == 0, "the unique symbol publishes", Tail(first.text, 400));
            LedgerTestRow? solo = LedgerRows(tree).Find(row => row.Symbol == "solo_probe");
            long id = solo != null ? solo.Id : 0;

            ResetGlobals(tree);
            AppendGlobal(tree, "0x141666CB0", "solo_probe");
            (int code, string text) second = RunGenerator(tree);
            Check(second.code == 1, "the new address fails the run");
            Check(second.text.Contains($"symbol solo_probe moved: id {id}", StringComparison.Ordinal) &&
                  second.text.Contains("0x141666C98 -> 0x141666CB0", StringComparison.Ordinal),
                "the refusal names the symbol, the id and both addresses", second.text.Trim());
        });

        Scenario("a curated name renames the ledger symbol in place", tree =>
        {
            string ledgerText = ToolCommon.ReadText(LedgerPath(tree)).Replace(
                "10852,function,function,Character.AbandonHeresy,0x1405A66C0",
                "10852,function,function,FUN_1405a66c0,0x1405A66C0", StringComparison.Ordinal);
            ToolCommon.WriteText(LedgerPath(tree), ledgerText);
            List<LedgerTestRow> before = LedgerRows(tree);

            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 0, "the curated names apply", Tail(result.text, 400));
            List<string> renameLines = Regex.Split(result.text, "\\r?\\n")
                .Where(line => line.Contains("[ck2al] rename", StringComparison.Ordinal))
                .ToList();
            Check(renameLines.Any(line => line.Contains(
                    "id 10852 at 0x1405A66C0: FUN_1405a66c0 -> Character.AbandonHeresy", StringComparison.Ordinal)),
                "the rename line names the id, address and both symbols",
                renameLines.Count > 0 ? renameLines[0] : "none");
            LedgerTestRow? row = LedgerRows(tree).Find(item => item.Id == 10852);
            Check(row != null && row.Symbol == "Character.AbandonHeresy" && row.Band == "function" &&
                  row.Kind == "function" && row.Address == "0x1405A66C0",
                "the ledger row is renamed in place",
                row is null ? "missing" : $"{row.Symbol}/{row.Band}/{row.Kind}/{row.Address}");
            List<LedgerTestRow> after = LedgerRows(tree);
            bool stable = before.Count == after.Count;
            for (int i = 0; stable && i < before.Count; i += 1)
            {
                if (before[i].Id != after[i].Id || before[i].Band != after[i].Band ||
                    before[i].Kind != after[i].Kind || before[i].Address != after[i].Address)
                {
                    stable = false;
                }
            }

            Check(stable, "no ledger id, band, kind or address moved");
            Check(Sha(BinPath(tree)) == ExpectedBinSha,
                "the address library bytes are unchanged", Sha(BinPath(tree)));

            List<List<string>> manifest = ParseCsvFile(Path.Combine(tree, "ck2al", "gen", "out", "ck2al-manifest.csv"));
            Dictionary<string, int> mcol = HeaderColumns(manifest[0]);
            List<string>? manifestRow = manifest.FirstOrDefault(item => item.Count > 0 && item[0] == "10852");
            Check(CellOf(manifest, mcol, 10852, "best_name") == "Character.AbandonHeresy" &&
                  CellOf(manifest, mcol, 10852, "source") == "ck2net-member|ck2net-native|ck2net-vtable" &&
                  CellOf(manifest, mcol, 10852, "role") == "effect" &&
                  CellOf(manifest, mcol, 10852, "owner") == "CAbandonHeresyEffect" &&
                  CellOf(manifest, mcol, 10852, "keyword") == "abandon_heresy" &&
                  CellOf(manifest, mcol, 10852, "type") == "bool" &&
                  CellOf(manifest, mcol, 10852, "params") == "()" &&
                  CellOf(manifest, mcol, 10852, "signature") == "bool Character.AbandonHeresy()" &&
                  CellOf(manifest, mcol, 10852, "summary") == "" &&
                  CellOf(manifest, mcol, 10852, "provenance") == "0x1405A66C0#L57" &&
                  CellOf(manifest, mcol, 10852, "confidence") == "1.0",
                "the manifest carries the canonical name and metadata",
                manifestRow is null ? "missing" : string.Join(",", manifestRow));
            Check(CellOf(manifest, mcol, 10852, "entry") == "0x1405A66C0" &&
                  CellOf(manifest, mcol, 10852, "rva") == "0x5A66C0",
                "the manifest id, entry and rva did not change");

            string manifestPath = Path.Combine(tree, "ck2al", "gen", "out", "ck2al-manifest.csv");
            string indexPath = Path.Combine(tree, "ck2al", "gen", "out", "ck2al-index.md");
            string ledgerBefore = Sha(LedgerPath(tree));
            string manifestBefore = Sha(manifestPath);
            string indexBefore = Sha(indexPath);
            (int code, string text) again = RunGenerator(tree);
            Check(again.code == 0, "the next run is green", Tail(again.text, 400));
            Check(!again.text.Contains("[ck2al] rename", StringComparison.Ordinal),
                "the second run prints no rename line", Tail(again.text, 400));
            Check(Sha(LedgerPath(tree)) == ledgerBefore && Sha(manifestPath) == manifestBefore &&
                  Sha(indexPath) == indexBefore,
                "the second run reproduces the ledger, manifest and index byte for byte");
            (int code, string text) check = RunGeneratorWithFlags(tree, "--check");
            Check(check.code == 0 &&
                  check.text.Contains("OK: 6 committed outputs match this generation", StringComparison.Ordinal),
                "the check run sees all six committed outputs", Tail(check.text, 400));
        });

        Scenario("removing a curated name reverts the symbol in place", tree =>
        {
            (int code, string text) first = RunGenerator(tree);
            Check(first.code == 0, "the curated name first applies", Tail(first.text, 400));
            EditNamesRow(tree, 10852, cells => cells[2] = "");
            (int code, string text) second = RunGenerator(tree);
            Check(second.code == 0, "the revert run is accepted", Tail(second.text, 400));
            Check(second.text.Contains(
                    "id 10852 at 0x1405A66C0: Character.AbandonHeresy -> FUN_1405a66c0", StringComparison.Ordinal),
                "the revert prints the rename line", Tail(second.text, 400));
            LedgerTestRow? row = LedgerRows(tree).Find(item => item.Id == 10852);
            Check(row != null && row.Symbol == "FUN_1405a66c0" && row.Band == "function" &&
                  row.Kind == "function" && row.Address == "0x1405A66C0",
                "the ledger symbol is reverted in place",
                row is null ? "missing" : $"{row.Symbol}/{row.Address}");
            List<List<string>> manifest = ParseCsvFile(Path.Combine(tree, "ck2al", "gen", "out", "ck2al-manifest.csv"));
            Dictionary<string, int> mcol = HeaderColumns(manifest[0]);
            List<string>? manifestRow = manifest.FirstOrDefault(item => item.Count > 0 && item[0] == "10852");
            Check(CellOf(manifest, mcol, 10852, "best_name") == "FUN_1405a66c0" &&
                  CellOf(manifest, mcol, 10852, "role") == "effect" &&
                  CellOf(manifest, mcol, 10852, "entry") == "0x1405A66C0",
                "the manifest falls back to the miner symbol and keeps the metadata",
                manifestRow is null ? "missing" : string.Join(",", manifestRow));
            Check(Sha(BinPath(tree)) == ExpectedBinSha, "the bin is unchanged by the revert", Sha(BinPath(tree)));
            (int code, string text) third = RunGenerator(tree);
            Check(third.code == 0 && !third.text.Contains("[ck2al] rename", StringComparison.Ordinal),
                "a further run is clean", Tail(third.text, 400));
        });

        Scenario("a duplicate curated name is refused", tree =>
        {
            EditNamesRow(tree, 12905, cells => cells[2] = "Character.AbandonHeresy");
            string ledgerBefore = Sha(LedgerPath(tree));
            string committedBin = Path.Combine(repoRoot, "ck2al", "dist", "ck2al-3-3-3-0.bin");
            string binBefore = Sha(committedBin);
            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 1, "the duplicate fails the run");
            Check(result.text.Contains("duplicate name 'Character.AbandonHeresy'", StringComparison.Ordinal),
                "the refusal names the duplicate", result.text.Trim());
            Check(Sha(LedgerPath(tree)) == ledgerBefore && Sha(committedBin) == binBefore && !File.Exists(BinPath(tree)),
                "the ledger and bin are untouched");
            Check(!Directory.Exists(Path.Combine(tree, "ck2al", "gen", "out")),
                "no output view was written before validation");
        });

        Scenario("a curated name colliding with an existing ledger symbol is refused", tree =>
        {
            EditNamesRow(tree, 10852, cells => cells[2] = "do_tolower");
            string ledgerBefore = Sha(LedgerPath(tree));
            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 1, "the collision fails the run");
            Check(result.text.Contains(
                    "curated names id 10852: name 'do_tolower' is not unique in the ledger (also id 2612",
                    StringComparison.Ordinal),
                "the refusal names the id and the colliding symbol owner", result.text.Trim());
            Check(Sha(LedgerPath(tree)) == ledgerBefore, "the ledger is untouched");
            Check(!Directory.Exists(Path.Combine(tree, "ck2al", "gen", "out")),
                "no output view was written before validation");
        });

        Scenario("an unknown curated id is refused", tree =>
        {
            EditNamesRow(tree, 202270, cells => cells[0] = "99999999");
            string ledgerBefore = Sha(LedgerPath(tree));
            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 1, "the unknown id fails the run");
            Check(result.text.Contains("unknown id 99999999", StringComparison.Ordinal),
                "the refusal names the unknown id", result.text.Trim());
            Check(Sha(LedgerPath(tree)) == ledgerBefore, "the ledger is untouched");
        });

        Scenario("a curated address mismatch is refused", tree =>
        {
            EditNamesRow(tree, 10852, cells => cells[1] = "0x1405A66C1");
            string ledgerBefore = Sha(LedgerPath(tree));
            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 1, "the mismatch fails the run");
            Check(result.text.Contains(
                    "id 10852 address 0x1405A66C1 differs from the ledger 0x1405A66C0", StringComparison.Ordinal),
                "the refusal names the id, the given address and the ledger address", result.text.Trim());
            Check(Sha(LedgerPath(tree)) == ledgerBefore, "the ledger is untouched");
        });

        Scenario("summary and signature validation is refused", tree =>
        {
            string ledgerBefore = Sha(LedgerPath(tree));
            EditNamesRow(tree, 10852, cells => cells[9] = new string('a', 161));
            (int code, string text) longSummary = RunGenerator(tree);
            Check(longSummary.code == 1 && longSummary.text.Contains("summary exceeds 160 chars", StringComparison.Ordinal),
                "a 161-char summary is refused", longSummary.text.Trim());

            EditNamesRow(tree, 10852, cells => cells[9] = "see artifact:notes for details");
            (int code, string text) bannedSummary = RunGenerator(tree);
            Check(bannedSummary.code == 1 && bannedSummary.text.Contains("summary contains banned text", StringComparison.Ordinal),
                "a banned summary token is refused", bannedSummary.text.Trim());

            EditNamesRow(tree, 10852, cells =>
            {
                cells[9] = "";
                cells[11] = "NaN";
            });
            (int code, string text) nanConfidence = RunGenerator(tree);
            Check(nanConfidence.code == 1 && nanConfidence.text.Contains("invalid confidence 'NaN'", StringComparison.Ordinal),
                "a NaN confidence is refused", nanConfidence.text.Trim());

            EditNamesRow(tree, 10852, cells => cells[11] = "Infinity");
            (int code, string text) infiniteConfidence = RunGenerator(tree);
            Check(infiniteConfidence.code == 1 && infiniteConfidence.text.Contains("invalid confidence 'Infinity'", StringComparison.Ordinal),
                "an infinite confidence is refused", infiniteConfidence.text.Trim());

            EditNamesRow(tree, 10852, cells => cells[11] = "1.0");
            EditNamesRow(tree, 10852, cells =>
            {
                cells[9] = "";
                cells[8] = "bool " + new string('x', 201) + "()";
            });
            (int code, string text) longSignature = RunGenerator(tree);
            Check(longSignature.code == 1 && longSignature.text.Contains("signature exceeds 200 chars", StringComparison.Ordinal),
                "a 201-char signature is refused", longSignature.text.Trim());

            EditNamesRow(tree, 10852, cells => cells[8] = "bool FUN_1405a66c0()");
            (int code, string text) bannedSignature = RunGenerator(tree);
            Check(bannedSignature.code == 1 && bannedSignature.text.Contains("signature contains banned text", StringComparison.Ordinal),
                "a banned signature token is refused", bannedSignature.text.Trim());

            Check(Sha(LedgerPath(tree)) == ledgerBefore, "the ledger is untouched by each refusal");
            Check(!Directory.Exists(Path.Combine(tree, "ck2al", "gen", "out")),
                "no output view was written before validation");
        });

        Scenario("a curated name disagreeing with globals or the vtable class is refused", tree =>
        {
            string ledgerBefore = Sha(LedgerPath(tree));
            EditNamesRow(tree, 202245, cells => cells[2] = "token_table_alias");
            (int code, string text) globalsConflict = RunGenerator(tree);
            Check(globalsConflict.code == 1 &&
                  globalsConflict.text.Contains("name 'token_table_alias' disagrees with globals.csv name 'token_table_base'", StringComparison.Ordinal),
                "a name disagreeing with globals.csv is refused", globalsConflict.text.Trim());
            Check(Sha(LedgerPath(tree)) == ledgerBefore, "the ledger is untouched by the globals refusal");

            EditNamesRow(tree, 202245, cells => cells[2] = "token_table_base");
            EditNamesRow(tree, 200320, cells => cells[2] = "CClaimEffectAlias");
            (int code, string text) vtableConflict = RunGenerator(tree);
            Check(vtableConflict.code == 1 &&
                  vtableConflict.text.Contains("name 'CClaimEffectAlias' disagrees with vtable class_name 'CAddClaimEffect'", StringComparison.Ordinal),
                "a name disagreeing with the vtable class_name is refused", vtableConflict.text.Trim());
            Check(Sha(LedgerPath(tree)) == ledgerBefore, "the ledger is untouched by the vtable refusal");
            Check(!Directory.Exists(Path.Combine(tree, "ck2al", "gen", "out")),
                "no output view was written before validation");
        });

        Scenario("--init-ledger validates names.csv before writing the ledger", tree =>
        {
            File.Delete(LedgerPath(tree));
            File.Delete(NamesPath(tree));
            (int code, string text) missingNames = RunGeneratorWithFlags(tree, "--init-ledger");
            Check(missingNames.code == 1 && missingNames.text.Contains("curated names not found", StringComparison.Ordinal),
                "a missing names.csv fails --init-ledger", missingNames.text.Trim());
            Check(!File.Exists(LedgerPath(tree)), "no ledger was written without names.csv");

            ToolCommon.WriteText(NamesPath(tree), "id,address\n1,0x140000100\n");
            (int code, string text) badNames = RunGeneratorWithFlags(tree, "--init-ledger");
            Check(badNames.code == 1 && badNames.text.Contains("curated names header must be exactly", StringComparison.Ordinal),
                "an invalid names.csv fails --init-ledger", badNames.text.Trim());
            Check(!File.Exists(LedgerPath(tree)), "no ledger was written for an invalid names.csv");

            ToolCommon.WriteText(NamesPath(tree), ImportCk2alNames.Header + "\n");
            (int code, string text) ok = RunGeneratorWithFlags(tree, "--init-ledger");
            Check(ok.code == 0, "a valid names.csv publishes the ledger", Tail(ok.text, 400));
            Check(File.Exists(LedgerPath(tree)) && LedgerRows(tree).Count > 0,
                "the ledger is written once names.csv validates");
        });

        Scenario("manifest and data columns carry the curated metadata", tree =>
        {
            (int code, string text) result = RunGenerator(tree);
            Check(result.code == 0, "the generator writes the views", Tail(result.text, 400));
            string manifestPath = Path.Combine(tree, "ck2al", "gen", "out", "ck2al-manifest.csv");
            string dataPath = Path.Combine(tree, "ck2al", "gen", "out", "ck2al-data.csv");
            string indexPath = Path.Combine(tree, "ck2al", "gen", "out", "ck2al-index.md");

            List<List<string>> manifest = ParseCsvFile(manifestPath);
            Check(string.Join(",", manifest[0]) ==
                  "id,entry,rva,best_name,source,kind,size,tu,section,role,owner,keyword,type,params,signature,summary,provenance,confidence",
                "the manifest header keeps the nine old columns and appends nine",
                string.Join(",", manifest[0]));
            Check(manifest.Skip(1).All(row => row.Count == 18), "every manifest row has 18 columns");
            Dictionary<string, int> mcol = HeaderColumns(manifest[0]);
            Check(CellOf(manifest, mcol, 10852, "best_name") == "Character.AbandonHeresy" &&
                  CellOf(manifest, mcol, 10852, "role") == "effect" &&
                  CellOf(manifest, mcol, 10852, "provenance") == "0x1405A66C0#L57" &&
                  CellOf(manifest, mcol, 10852, "confidence") == "1.0",
                "a function row carries the curated columns");
            Check(CellOf(manifest, mcol, 202245, "best_name") == "token_table_base" &&
                  CellOf(manifest, mcol, 202245, "source") == "ck2al-globals" &&
                  CellOf(manifest, mcol, 202245, "role") == "global" &&
                  CellOf(manifest, mcol, 202245, "provenance") == "0x1413D7110",
                "a global row keeps its curated name and global provenance");

            List<List<string>> data = ParseCsvFile(dataPath);
            Check(string.Join(",", data[0]) ==
                  "id,address,rva,name,kind,source,role,owner,keyword,type,params,signature,summary,provenance,confidence",
                "the data header keeps the six old columns and appends nine",
                string.Join(",", data[0]));
            Check(data.Skip(1).All(row => row.Count == 15), "every data row has 15 columns");
            Dictionary<string, int> dcol = HeaderColumns(data[0]);
            Check(CellOf(data, dcol, 200320, "name") == "CAddClaimEffect" &&
                  CellOf(data, dcol, 200320, "source") == "ck2net-vtable" &&
                  CellOf(data, dcol, 200320, "role") == "vtable" &&
                  CellOf(data, dcol, 200320, "owner") == "CAddClaimEffect" &&
                  CellOf(data, dcol, 200320, "provenance") == "0x1403CDEB0#L1-L1",
                "a named vtable row carries the curated columns");
            Check(CellOf(data, dcol, 200000, "name") == "PTR_FUN_140ff2d40" &&
                  CellOf(data, dcol, 200000, "role") == "vtable" &&
                  CellOf(data, dcol, 200000, "source") == "ck2net-vtable",
                "a documented row with an empty curated name keeps its ledger symbol");

            string index = ToolCommon.ReadText(indexPath);
            Check(index.Contains("# CK2AL index", StringComparison.Ordinal) &&
                  index.Contains(
                      "| id | address | signature | name | keyword | owner | summary | source | confidence |",
                      StringComparison.Ordinal) &&
                  index.Contains("## function / effect (55)", StringComparison.Ordinal) &&
                  index.Contains(
                      "| 10852 | 0x1405A66C0 | bool Character.AbandonHeresy() | Character.AbandonHeresy | abandon_heresy | CAbandonHeresyEffect |  | ck2net-member\\|ck2net-native\\|ck2net-vtable | 1.0 |",
                      StringComparison.Ordinal) &&
                  index.Contains("## Anonymous ids", StringComparison.Ordinal) &&
                  index.Contains("| **all** | **12805** | **81082** | **93887** |", StringComparison.Ordinal),
                "the index has the grouped tables and the anonymous footer");
            Check(Sha(BinPath(tree)) == ExpectedBinSha, "the bin hash is unchanged", Sha(BinPath(tree)));
            (int code, string text) check = RunGeneratorWithFlags(tree, "--check");
            Check(check.code == 0 &&
                  check.text.Contains("OK: 6 committed outputs match this generation", StringComparison.Ordinal),
                "the check run confirms six outputs", Tail(check.text, 400));
        });

        output.WriteLine($"\nledger test: {checks} check(s), {failures} failure(s)");
        return failures == 0 ? 0 : 1;
    }
}
