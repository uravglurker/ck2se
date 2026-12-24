using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;

namespace Ck2se.Tools;

public static class ImportCk2alNames
{
    public const string Header =
        "id,address,name,role,owner,keyword,type,params,signature,summary,source,confidence,provenance";

    private static readonly string[] Columns =
    {
        "id", "address", "name", "role", "owner", "keyword", "type", "params", "signature", "summary",
        "source", "confidence", "provenance",
    };

    private static readonly string[] AllowedRoles = { "field", "effect", "trigger", "command", "dispatch", "engine", "vtable", "global", "code" };

    private static readonly string[] TokenOrder =
    {
        "ck2net-member", "ck2net-native", "ck2net-dispatch", "ck2net-vtable", "ck2net-runtime",
        "ck2net-census", "ck2net-docs", "kb-name", "kb-keyword", "kb-claim", "findings", "curated",
        "ck2al-globals",
    };

    private static readonly HashSet<string> AllowedTokens = new(TokenOrder, StringComparer.Ordinal);

    private static readonly Regex RawAddress = new("0x1[0-9a-fA-F]{8}", RegexOptions.Compiled);
    private static readonly Regex Locator = new("0x1[0-9a-fA-F]{8}(?:#L\\d+(?:-L\\d+)?)?", RegexOptions.Compiled);
    private static readonly Regex NamePattern = new("^[A-Za-z_~][A-Za-z0-9_:.]*$", RegexOptions.Compiled);
    private static readonly Regex KeywordPattern = new("^[A-Za-z_][A-Za-z0-9_]*(?:\\|[A-Za-z_][A-Za-z0-9_]*)*$", RegexOptions.Compiled);
    private static readonly Regex LocatorPattern = new("^0x1[0-9A-F]{8}(?:#L\\d+(?:-L\\d+)?)?$", RegexOptions.Compiled);
    private static readonly Regex Identifier = new("^[A-Za-z_][A-Za-z0-9_]*$", RegexOptions.Compiled);
    private static readonly Regex SyntheticPrefix = new("^(?:FUN_|DAT_|PTR_|sub_|LAB_|Unwind@)", RegexOptions.Compiled);
    private static readonly Regex BannedText = new(
        "artifact:|\\bout" + "/|docs" + "/findings|ck2-[a-z0-9]|\\bFUN_|\\bDAT_|\\bPTR_FUN_|\\bPTR_DAT_|\\bsub_|\\bLAB_|Unwind@|0x1[0-9a-fA-F]{8}|\\bclaim \\d+\\b|smoke test",
        RegexOptions.Compiled | RegexOptions.IgnoreCase);

    private sealed class CsvTable
    {
        public readonly List<Dictionary<string, string>> Rows = new();

        public static CsvTable Load(string root, string relative, params string[] required)
        {
            string path = Path.Combine(root, relative.Replace('/', Path.DirectorySeparatorChar));
            if (!File.Exists(path))
            {
                throw new ToolException("import-ck2al-names: missing input " + relative);
            }

            List<List<string>> parsed = Ck2AlCsv.Parse(ToolCommon.ReadText(path));
            if (parsed.Count == 0)
            {
                throw new ToolException("import-ck2al-names: empty input " + relative);
            }

            string[] header = parsed[0].Select(cell => cell.Trim()).ToArray();
            foreach (string column in required)
            {
                if (Array.IndexOf(header, column) < 0)
                {
                    throw new ToolException("import-ck2al-names: " + relative + " has no column " + column);
                }
            }

            var table = new CsvTable();
            for (int i = 1; i < parsed.Count; i += 1)
            {
                List<string> cells = parsed[i];
                if (cells.Count == 0 || (cells.Count == 1 && cells[0].Trim() == ""))
                {
                    continue;
                }

                var row = new Dictionary<string, string>(StringComparer.Ordinal);
                for (int c = 0; c < header.Length; c += 1)
                {
                    row[header[c]] = c < cells.Count ? cells[c].Trim() : "";
                }

                table.Rows.Add(row);
            }

            return table;
        }
    }

    private sealed class LedgerRow
    {
        public long Id;
        public string Band = "";
        public string Kind = "";
        public string Symbol = "";
        public string Address = "";
    }

    private sealed class MechRow
    {
        public string Name = "";
        public string Role = "";
        public string Owner = "";
        public string VtableOwner = "";
        public string BaseOwner = "";
        public string Keyword = "";
        public string Type = "";
        public string Params = "";
        public string Signature = "";
        public string Provenance = "";
        public string Confidence = "";
        public readonly List<string> Tokens = new();
    }

    private sealed class OutputRow
    {
        public long Id;
        public string Address = "";
        public string Name = "";
        public string Role = "";
        public string Owner = "";
        public string Keyword = "";
        public string Type = "";
        public string Params = "";
        public string Signature = "";
        public string Summary = "";
        public string Source = "";
        public string Confidence = "";
        public string Provenance = "";
    }

    private sealed class MemberRow
    {
        public int Index;
        public string Base = "";
        public string Member = "";
        public string Script = "";
        public string CsType = "";
        public string Source = "";
        public string Path = "";
        public string Get = "";
        public string Set = "";
        public string Access = "";
        public string Exemption = "";
        public string Locator = "";
        public string Note = "";
    }

    private sealed class NativeRow
    {
        public int Index;
        public string Base = "";
        public string Member = "";
        public string Script = "";
        public string Kind = "";
        public string Shape = "";
        public string CsType = "";
        public string Locator = "";
    }

    private sealed class VtableRow
    {
        public string Vtable = "";
        public long Slot;
        public string MethodEntry = "";
        public string MethodName = "";
        public string ClassName = "";
        public string OwnLength = "";
        public string MethodLocator = "";
        public string StoringFunctions = "";
        public string StoringCtorFunctions = "";
    }

    private static string Addr(string address)
    {
        return address.Trim().ToLowerInvariant();
    }

    private static bool TryAddress(string text, out string normalized)
    {
        normalized = "";
        Match match = RawAddress.Match(text ?? "");
        if (!match.Success)
        {
            return false;
        }

        long value = ToolCommon.ParseIntHex(match.Value);
        if (value == long.MinValue)
        {
            return false;
        }

        normalized = "0x" + value.ToString("X", CultureInfo.InvariantCulture);
        return true;
    }

    private static List<string> ExtractAddresses(string text)
    {
        var result = new List<string>();
        foreach (Match match in RawAddress.Matches(text ?? ""))
        {
            long value = ToolCommon.ParseIntHex(match.Value);
            if (value != long.MinValue)
            {
                result.Add("0x" + value.ToString("X", CultureInfo.InvariantCulture));
            }
        }

        return result;
    }

    private static string NormalizeLocator(string text, string fallback)
    {
        Match match = Locator.Match(text ?? "");
        if (!match.Success)
        {
            return fallback;
        }

        long value = ToolCommon.ParseIntHex(match.Value.Substring(0, 11));
        if (value == long.MinValue)
        {
            return fallback;
        }

        string result = "0x" + value.ToString("X", CultureInfo.InvariantCulture) + match.Value.Substring(11);
        return LocatorPattern.IsMatch(result) ? result : fallback;
    }

    private static List<LedgerRow> LoadLedger(string root)
    {
        string path = Path.Combine(root, "ck2al", "gen", "ledger.csv");
        if (!File.Exists(path))
        {
            throw new ToolException("import-ck2al-names: missing input ck2al/gen/ledger.csv");
        }

        string text = ToolCommon.ReadText(path).Replace("\r\n", "\n");
        var kept = new List<string>();
        foreach (string line in text.Split('\n'))
        {
            if (line.StartsWith('#') || line.Trim() == "")
            {
                continue;
            }

            kept.Add(line);
        }

        List<List<string>> parsed = Ck2AlCsv.Parse(string.Join("\n", kept) + "\n");
        if (parsed.Count < 2 || string.Join(",", parsed[0].Select(cell => cell.Trim())) != "id,band,kind,symbol,address")
        {
            throw new ToolException("import-ck2al-names: ck2al/gen/ledger.csv header mismatch");
        }

        var rows = new List<LedgerRow>();
        for (int i = 1; i < parsed.Count; i += 1)
        {
            List<string> cells = parsed[i];
            if (cells.Count < 5)
            {
                continue;
            }

            if (!long.TryParse(cells[0].Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out long id))
            {
                throw new ToolException("import-ck2al-names: ledger.csv row " + (i + 1) + " has a non-numeric id");
            }

            long value = ToolCommon.ParseIntHex(cells[4].Trim());
            if (value == long.MinValue)
            {
                throw new ToolException("import-ck2al-names: ledger.csv id " + id + " has a bad address");
            }

            rows.Add(new LedgerRow
            {
                Id = id,
                Band = cells[1].Trim(),
                Kind = cells[2].Trim(),
                Symbol = cells[3].Trim(),
                Address = "0x" + value.ToString("X", CultureInfo.InvariantCulture),
            });
        }

        rows.Sort((left, right) => left.Id.CompareTo(right.Id));
        return rows;
    }

    private static Dictionary<long, string> LoadGlobals(string root, Dictionary<string, long> byAddress)
    {
        CsvTable table = CsvTable.Load(root, "ck2al/gen/globals.csv", "address", "name", "source", "kind");
        var result = new Dictionary<long, string>();
        foreach (Dictionary<string, string> row in table.Rows)
        {
            if (!TryAddress(row["address"], out string address) || !byAddress.TryGetValue(Addr(address), out long id))
            {
                continue;
            }

            result[id] = row["name"].Trim();
        }

        return result;
    }

    private static MechRow Ensure(Dictionary<long, MechRow> map, long id)
    {
        if (!map.TryGetValue(id, out MechRow? row))
        {
            row = new MechRow();
            map[id] = row;
        }

        return row;
    }

    private static void AddToken(MechRow row, string token)
    {
        if (!row.Tokens.Contains(token))
        {
            row.Tokens.Add(token);
        }
    }

    private static bool IsValidKeyword(string token)
    {
        return Identifier.IsMatch(token);
    }

    private static void AddKeywords(MechRow row, IEnumerable<string> keywords)
    {
        var parts = row.Keyword.Length == 0 ? new List<string>() : row.Keyword.Split('|').ToList();
        foreach (string keyword in keywords)
        {
            if (!IsValidKeyword(keyword) || parts.Contains(keyword))
            {
                continue;
            }

            parts.Add(keyword);
        }

        row.Keyword = string.Join("|", parts);
    }

    private static List<string> ScriptTokens(string script)
    {
        var result = new List<string>();
        foreach (string part in (script ?? "").Split('|'))
        {
            string token = part.Trim();
            if (token.Length > 0 && IsValidKeyword(token))
            {
                result.Add(token);
            }
        }

        return result;
    }

    private static string OwnerFromClass(string className)
    {
        if (string.IsNullOrEmpty(className))
        {
            return "";
        }

        string head = className.Split(new[] { "::" }, StringSplitOptions.None)[0];
        return NamePattern.IsMatch(head) && !SyntheticPrefix.IsMatch(head) ? head : "";
    }

    public static int Run(string root, string[] flags)
    {
        bool check = false;
        string? curatedOverride = null;
        for (int i = 0; i < flags.Length; i += 1)
        {
            if (flags[i] == "--check")
            {
                check = true;
            }
            else if (flags[i] == "--curated" && i + 1 < flags.Length)
            {
                curatedOverride = flags[i + 1];
                i += 1;
            }
            else
            {
                throw new ToolException("import-ck2al-names: unknown option '" + flags[i] + "'");
            }
        }

        string namesPath = Path.Combine(root, "ck2al", "gen", "names.csv");
        string curatedPath = curatedOverride ?? namesPath;
        string built = BuildText(root, curatedPath, out int rowCount, out string? curatedError);
        if (curatedError != null)
        {
            throw new ToolException(curatedError);
        }

        if (check)
        {
            if (!File.Exists(namesPath))
            {
                throw new ToolException("import-ck2al-names: missing checked-in ck2al/gen/names.csv");
            }

            string current = ToolCommon.ReadText(namesPath);
            if (current == built)
            {
                Console.WriteLine("import-ck2al-names: check OK: " + rowCount + " rows match ck2al/gen/names.csv");
                return 0;
            }

            string[] expected = built.Split('\n');
            string[] actual = current.Replace("\r\n", "\n").Split('\n');
            int limit = Math.Max(expected.Length, actual.Length);
            for (int i = 0; i < limit; i += 1)
            {
                string left = i < expected.Length ? expected[i] : "<missing>";
                string right = i < actual.Length ? actual[i] : "<missing>";
                if (left != right)
                {
                    Console.Error.WriteLine("import-ck2al-names: drift at line " + (i + 1));
                    Console.Error.WriteLine("  expected: " + Clip(left));
                    Console.Error.WriteLine("  actual:   " + Clip(right));
                    break;
                }
            }

            Console.Error.WriteLine("import-ck2al-names: drift: ck2al/gen/names.csv differs from the imported tables (" + rowCount + " rows)");
            return 1;
        }

        ToolCommon.WriteText(namesPath, built);
        Console.WriteLine("import-ck2al-names: wrote " + rowCount + " rows to ck2al/gen/names.csv");
        return 0;
    }

    private static string Clip(string text)
    {
        return text.Length <= 200 ? text : text.Substring(0, 200) + "...";
    }

    public static string BuildText(string root, string curatedPath, out int rowCount, out string? curatedError)
    {
        curatedError = null;
        List<LedgerRow> ledger = LoadLedger(root);
        var byId = ledger.ToDictionary(row => row.Id);
        var byAddress = ledger.ToDictionary(row => Addr(row.Address), row => row.Id);

        var curated = new Dictionary<long, OutputRow>();
        if (File.Exists(curatedPath))
        {
            curated = LoadCurated(curatedPath, byId, out curatedError);
            if (curatedError != null)
            {
                rowCount = 0;
                return "";
            }
        }
        else if (Path.GetFullPath(curatedPath) == Path.GetFullPath(Path.Combine(root, "ck2al", "gen", "names.csv")))
        {
            curated = new Dictionary<long, OutputRow>();
        }
        else
        {
            curatedError = "import-ck2al-names: missing curated input " + curatedPath;
            rowCount = 0;
            return "";
        }

        var mech = new Dictionary<long, MechRow>();
        var memberRows = CsvTable.Load(root, "ck2net/gen/base/members.csv",
            "entity", "base", "member", "script", "cs_type", "source", "path", "get", "set", "access", "status",
            "get_witness", "set_witness", "locator", "exemption", "note");
        var nativeRows = CsvTable.Load(root, "ck2net/gen/base/native-keys.csv",
            "entity", "base", "member", "script", "kind", "shape", "cs_type", "writer", "call", "witness", "locator");
        var vtableRows = CsvTable.Load(root, "ck2net/gen/census/vtable-classes.csv",
            "vtable", "slot", "method_entry", "method_name", "class_name", "own_length", "method_locator",
            "storing_functions", "storing_ctor_functions");
        var dispatchRows = CsvTable.Load(root, "ck2net/gen/census/key-dispatch.csv",
            "key", "arm_target", "arm_target_effect", "arm_target_trigger", "stub_ctor", "jmp_site", "factory", "evidence");
        var scopeRows = CsvTable.Load(root, "ck2net/gen/census/scope-links-2026-11-30.csv", "key", "locator");
        CsvTable globals = CsvTable.Load(root, "ck2al/gen/globals.csv", "address", "name", "source", "kind");

        var members = new List<MemberRow>();
        var membersById = new Dictionary<long, List<MemberRow>>();
        var fallbackProvenance = new Dictionary<long, string>();
        for (int i = 0; i < memberRows.Rows.Count; i += 1)
        {
            Dictionary<string, string> row = memberRows.Rows[i];
            var member = new MemberRow
            {
                Index = i,
                Base = row["base"].Trim(),
                Member = row["member"].Trim(),
                Script = row["script"].Trim(),
                CsType = row["cs_type"].Trim(),
                Source = row["source"].Trim(),
                Path = row["path"].Trim(),
                Get = row["get"].Trim(),
                Set = row["set"].Trim(),
                Access = row["access"].Trim(),
                Exemption = row["exemption"].Trim(),
                Locator = row["locator"].Trim(),
                Note = row["note"].Trim(),
            };
            members.Add(member);
            foreach (string column in new[] { "get_witness", "set_witness" })
            {
                if (long.TryParse(row[column].Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out long witness) &&
                    witness > 0 && byId.ContainsKey(witness))
                {
                    if (!membersById.TryGetValue(witness, out List<MemberRow>? list))
                    {
                        list = new List<MemberRow>();
                        membersById[witness] = list;
                    }

                    list.Add(member);
                }
            }

            foreach (string address in ExtractAddresses(row["locator"]))
            {
                if (byAddress.TryGetValue(Addr(address), out long id))
                {
                    fallbackProvenance.TryAdd(id, NormalizeLocator(row["locator"], byId[id].Address));
                }
            }

            foreach (string address in ExtractAddresses(row["note"]))
            {
                if (byAddress.TryGetValue(Addr(address), out long id))
                {
                    fallbackProvenance.TryAdd(id, byId[id].Address);
                }
            }
        }

        var natives = new List<NativeRow>();
        var nativeById = new Dictionary<long, List<NativeRow>>();
        for (int i = 0; i < nativeRows.Rows.Count; i += 1)
        {
            Dictionary<string, string> row = nativeRows.Rows[i];
            var native = new NativeRow
            {
                Index = i,
                Base = row["base"].Trim(),
                Member = row["member"].Trim(),
                Script = row["script"].Trim(),
                Kind = row["kind"].Trim(),
                Shape = row["shape"].Trim(),
                CsType = row["cs_type"].Trim(),
                Locator = row["locator"].Trim(),
            };
            natives.Add(native);
            var seenIds = new HashSet<long>();
            foreach (string column in new[] { "writer", "call", "witness" })
            {
                foreach (string address in ExtractAddresses(row[column]))
                {
                    if (byAddress.TryGetValue(Addr(address), out long id) && seenIds.Add(id))
                    {
                        if (!nativeById.TryGetValue(id, out List<NativeRow>? list))
                        {
                            list = new List<NativeRow>();
                            nativeById[id] = list;
                        }

                        list.Add(native);
                    }
                }
            }
        }

        var vtables = new List<VtableRow>();
        for (int i = 0; i < vtableRows.Rows.Count; i += 1)
        {
            Dictionary<string, string> row = vtableRows.Rows[i];
            vtables.Add(new VtableRow
            {
                Vtable = row["vtable"].Trim(),
                Slot = long.TryParse(row["slot"].Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out long slot) ? slot : 0,
                MethodEntry = row["method_entry"].Trim(),
                MethodName = row["method_name"].Trim(),
                ClassName = row["class_name"].Trim(),
                OwnLength = row["own_length"].Trim(),
                MethodLocator = row["method_locator"].Trim(),
                StoringFunctions = row["storing_functions"].Trim(),
                StoringCtorFunctions = row["storing_ctor_functions"].Trim(),
            });
        }

        var vtableByVtable = new Dictionary<long, List<VtableRow>>();
        var vtableByMethod = new Dictionary<long, List<VtableRow>>();
        var vtableCoverage = new Dictionary<long, string>();
        foreach (VtableRow row in vtables)
        {
            if (TryAddress(row.Vtable, out string vtableAddr) && byAddress.TryGetValue(Addr(vtableAddr), out long vtableId))
            {
                if (!vtableByVtable.TryGetValue(vtableId, out List<VtableRow>? list))
                {
                    list = new List<VtableRow>();
                    vtableByVtable[vtableId] = list;
                }

                list.Add(row);
                vtableCoverage.TryAdd(vtableId, NormalizeLocator(row.MethodLocator, byId[vtableId].Address));
            }

            if (TryAddress(row.MethodEntry, out string entryAddr) && byAddress.TryGetValue(Addr(entryAddr), out long entryId))
            {
                if (!vtableByMethod.TryGetValue(entryId, out List<VtableRow>? list))
                {
                    list = new List<VtableRow>();
                    vtableByMethod[entryId] = list;
                }

                list.Add(row);
                string locator = NormalizeLocator(row.MethodLocator, byId[entryId].Address);
                if (!vtableCoverage.TryGetValue(entryId, out string? existing) || locator.Length < existing.Length)
                {
                    vtableCoverage[entryId] = locator;
                }
            }

            foreach (string address in ExtractAddresses(row.StoringFunctions).Concat(ExtractAddresses(row.StoringCtorFunctions)))
            {
                if (byAddress.TryGetValue(Addr(address), out long id))
                {
                    vtableCoverage.TryAdd(id, byId[id].Address);
                }
            }
        }

        var vtableClassUse = new Dictionary<string, int>(StringComparer.Ordinal);
        foreach (KeyValuePair<long, List<VtableRow>> pair in vtableByVtable)
        {
            foreach (string className in pair.Value.Select(row => row.ClassName).Where(name => name.Length > 0).Distinct())
            {
                vtableClassUse.TryAdd(className, 0);
                vtableClassUse[className] += 1;
            }
        }

        var dispatchById = new Dictionary<long, List<Dictionary<string, string>>>();
        var dispatchProvenance = new Dictionary<long, string>();
        foreach (Dictionary<string, string> row in dispatchRows.Rows)
        {
            var seenIds = new HashSet<long>();
            foreach (string column in new[] { "jmp_site", "arm_target", "arm_target_effect", "arm_target_trigger", "stub_ctor" })
            {
                foreach (string address in ExtractAddresses(row[column]))
                {
                    if (byAddress.TryGetValue(Addr(address), out long id) && seenIds.Add(id))
                    {
                        if (!dispatchById.TryGetValue(id, out List<Dictionary<string, string>>? list))
                        {
                            list = new List<Dictionary<string, string>>();
                            dispatchById[id] = list;
                        }

                        list.Add(row);
                        dispatchProvenance.TryAdd(id, NormalizeLocator(address, byId[id].Address));
                    }
                }
            }
        }

        var scopeKeys = new Dictionary<long, List<string>>();
        var scopeProvenance = new Dictionary<long, string>();
        foreach (Dictionary<string, string> row in scopeRows.Rows)
        {
            foreach (string address in ExtractAddresses(row["locator"]))
            {
                if (byAddress.TryGetValue(Addr(address), out long id))
                {
                    if (!scopeKeys.TryGetValue(id, out List<string>? list))
                    {
                        list = new List<string>();
                        scopeKeys[id] = list;
                    }

                    string key = row["key"].Trim();
                    if (IsValidKeyword(key) && !list.Contains(key))
                    {
                        list.Add(key);
                    }

                    scopeProvenance.TryAdd(id, NormalizeLocator(row["locator"], byId[id].Address));
                }
            }
        }

        var globalById = new Dictionary<long, Dictionary<string, string>>();
        foreach (Dictionary<string, string> row in globals.Rows)
        {
            if (TryAddress(row["address"], out string address) && byAddress.TryGetValue(Addr(address), out long id))
            {
                globalById[id] = row;
            }
        }

        var allMechanicalIds = new SortedSet<long>();
        foreach (long id in membersById.Keys.Concat(fallbackProvenance.Keys).Concat(nativeById.Keys)
                     .Concat(vtableCoverage.Keys).Concat(dispatchById.Keys).Concat(scopeKeys.Keys).Concat(globalById.Keys))
        {
            allMechanicalIds.Add(id);
        }

        foreach (long id in allMechanicalIds)
        {
            MechRow mechRow = Ensure(mech, id);
            LedgerRow ledgerRow = byId[id];

            if (membersById.TryGetValue(id, out List<MemberRow>? witnessRows))
            {
                AddToken(mechRow, "ck2net-member");
                foreach (MemberRow member in witnessRows)
                {
                    AddKeywords(mechRow, ScriptTokens(member.Script));
                }

                MemberRow? chosen = ChooseMember(witnessRows, mechRow.Keyword);
                if (chosen != null)
                {
                    string qualified = chosen.Base + "." + chosen.Member;
                    if (NamePattern.IsMatch(qualified))
                    {
                        mechRow.Name = qualified;
                        mechRow.BaseOwner = chosen.Base;
                        bool fieldLike = IsFieldLike(chosen) && CountDistinctMembers(witnessRows, true) == 1;
                        if (fieldLike)
                        {
                            mechRow.Role = "field";
                            mechRow.Type = chosen.CsType;
                            mechRow.Params = "()";
                            string property = Writable(chosen) ? "{ get; set; }" : "{ get; }";
                            mechRow.Signature = mechRow.Type.Length > 0
                                ? mechRow.Type + " " + qualified + " " + property
                                : qualified + " " + property;
                        }
                        else
                        {
                            string kbClass = curated.TryGetValue(id, out OutputRow? curatedRow) ? curatedRow.Owner : "";
                            mechRow.Role = MemberRole(chosen, witnessRows, kbClass, nativeById.GetValueOrDefault(id));
                            mechRow.Type = chosen.CsType;
                            mechRow.Params = "()";
                        }
                    }
                }

                mechRow.Provenance = MemberProvenance(chosen, witnessRows, byId[id].Address);
                mechRow.Confidence = mechRow.Name.Length > 0 ? "1.0" : "";
            }

            if ((ledgerRow.Kind == "global" || ledgerRow.Kind == "code") && globalById.TryGetValue(id, out Dictionary<string, string>? globalRow))
            {
                AddToken(mechRow, "ck2al-globals");
                if (mechRow.Name.Length == 0)
                {
                    mechRow.Name = globalRow["name"].Trim();
                }

                mechRow.Role = globalRow["kind"].Trim() == "code" ? "code" : "global";
                mechRow.Owner = "";
                mechRow.BaseOwner = "";
                mechRow.Provenance = NormalizeLocator(globalRow["source"], ledgerRow.Address);
            }

            if (ledgerRow.Kind == "vtable")
            {
                AddToken(mechRow, "ck2net-vtable");
                if (vtableByVtable.TryGetValue(id, out List<VtableRow>? rows))
                {
                    string className = rows.Select(row => row.ClassName).Where(name => name.Length > 0).Distinct().OrderBy(name => name, StringComparer.Ordinal).FirstOrDefault() ?? "";
                    mechRow.Role = "vtable";
                    mechRow.VtableOwner = className;
                    if (mechRow.Name.Length == 0 && className.Length > 0 &&
                        vtableClassUse.TryGetValue(className, out int classUses) && classUses == 1)
                    {
                        mechRow.Name = className;
                    }

                    mechRow.Provenance = NormalizeLocator(rows.OrderBy(row => row.Slot).First().MethodLocator, ledgerRow.Address);
                }
                else
                {
                    mechRow.Role = "vtable";
                    mechRow.Provenance = vtableCoverage.TryGetValue(id, out string? coverage) ? coverage : ledgerRow.Address;
                }
            }

            if (vtableCoverage.TryGetValue(id, out string? vtableProvenance))
            {
                AddToken(mechRow, "ck2net-vtable");
                if (mechRow.Provenance.Length == 0)
                {
                    mechRow.Provenance = vtableProvenance;
                }

                if (vtableByMethod.TryGetValue(id, out List<VtableRow>? methodRows))
                {
                    var classes = methodRows.Select(row => row.ClassName).Where(name => name.Length > 0).Distinct().ToList();
                    if (classes.Count == 1)
                    {
                        mechRow.VtableOwner = classes[0];
                    }
                }
            }

            if (nativeById.TryGetValue(id, out List<NativeRow>? nativeList))
            {
                AddToken(mechRow, "ck2net-native");
                foreach (NativeRow native in nativeList)
                {
                    AddKeywords(mechRow, ScriptTokens(native.Script));
                }

                if (mechRow.Name.Length == 0)
                {
                    var pairs = nativeList.Where(row => row.Base.Length > 0 && row.Member.Length > 0)
                        .Select(row => row.Base + "." + row.Member).Distinct().ToList();
                    if (pairs.Count == 1 && NamePattern.IsMatch(pairs[0]))
                    {
                        NativeRow chosenNative = nativeList.First(row => row.Base.Length > 0 && row.Member.Length > 0 && row.Base + "." + row.Member == pairs[0]);
                        mechRow.Name = pairs[0];
                        mechRow.BaseOwner = chosenNative.Base;
                        mechRow.Role = chosenNative.Kind == "predicate" ? "trigger" : "command";
                        mechRow.Type = chosenNative.CsType;
                        mechRow.Params = chosenNative.Shape == "zero-arg" || chosenNative.Shape == "yes-no" ? "()" : "";
                        mechRow.Signature = mechRow.Params == "()"
                            ? (mechRow.Type.Length > 0 ? mechRow.Type + " " : "") + mechRow.Name + "()"
                            : mechRow.Type.Length > 0 ? mechRow.Type + " " + mechRow.Name : "";
                        mechRow.Provenance = NormalizeLocator(chosenNative.Locator, ledgerRow.Address);
                        mechRow.Confidence = "1.0";
                    }
                }

                var nativeTypes = nativeList.Select(row => row.CsType).Where(value => value.Length > 0).Distinct(StringComparer.Ordinal).ToList();
                if (mechRow.Type.Length == 0 && nativeTypes.Count == 1)
                {
                    mechRow.Type = nativeTypes[0];
                }

                if (mechRow.Params.Length == 0 && nativeList.All(row => row.Shape == "zero-arg" || row.Shape == "yes-no"))
                {
                    mechRow.Params = "()";
                }
            }

            if (dispatchById.TryGetValue(id, out List<Dictionary<string, string>>? dispatchList))
            {
                AddToken(mechRow, "ck2net-dispatch");
                var keys = new List<string>();
                foreach (Dictionary<string, string> row in dispatchList)
                {
                    string key = row["key"].Trim();
                    if (IsValidKeyword(key) && !keys.Contains(key))
                    {
                        keys.Add(key);
                    }
                }

                AddKeywords(mechRow, keys);
                if (mechRow.Name.Length == 0 && keys.Count == 1)
                {
                    mechRow.Name = keys[0];
                    if (mechRow.Role.Length == 0)
                    {
                        mechRow.Role = "dispatch";
                    }
                }

                if (mechRow.Role.Length == 0)
                {
                    mechRow.Role = "dispatch";
                }

                if (mechRow.Provenance.Length == 0 && dispatchProvenance.TryGetValue(id, out string? provenance))
                {
                    mechRow.Provenance = provenance;
                }
            }

            if (scopeKeys.TryGetValue(id, out List<string>? slKeys))
            {
                AddToken(mechRow, "ck2net-dispatch");
                AddKeywords(mechRow, slKeys);
                if (mechRow.Name.Length == 0 && slKeys.Count == 1 && mechRow.Role.Length == 0)
                {
                    // scope-links ids are evaluation bodies; keyword naming stays with key-dispatch arms.
                    mechRow.Role = "dispatch";
                }

                if (mechRow.Provenance.Length == 0 && scopeProvenance.TryGetValue(id, out string? provenance))
                {
                    mechRow.Provenance = provenance;
                }
            }

            if (fallbackProvenance.TryGetValue(id, out string? fallback) && mechRow.Provenance.Length == 0)
            {
                AddToken(mechRow, "ck2net-member");
                mechRow.Provenance = fallback;
            }

            if (mechRow.Provenance.Length == 0 || !LocatorPattern.IsMatch(mechRow.Provenance))
            {
                mechRow.Provenance = ledgerRow.Address;
            }
        }

        var ids = new SortedSet<long>(mech.Keys);
        foreach (long id in curated.Keys)
        {
            ids.Add(id);
        }

        var mechanicalNames = new HashSet<string>(
            mech.Values.Where(row => row.Name.Length > 0).Select(row => row.Name), StringComparer.Ordinal);
        var output = new List<OutputRow>();
        var names = new HashSet<string>(StringComparer.Ordinal);
        foreach (long id in ids)
        {
            LedgerRow ledgerRow = byId[id];
            mech.TryGetValue(id, out MechRow? m);
            curated.TryGetValue(id, out OutputRow? c);
            bool curatedNameUsed = false;
            string resolvedName = m != null && m.Name.Length > 0 ? m.Name : "";
            if (resolvedName.Length == 0 && c != null && c.Name.Length > 0 && NamePattern.IsMatch(c.Name) &&
                !SyntheticPrefix.IsMatch(c.Name) && !mechanicalNames.Contains(c.Name))
            {
                resolvedName = c.Name;
                curatedNameUsed = true;
            }

            var row = new OutputRow
            {
                Id = id,
                Address = ledgerRow.Address,
                Name = resolvedName,
                Summary = c?.Summary ?? "",
            };
            row.Role = m != null && m.Role.Length > 0 ? m.Role : c?.Role ?? "";
            row.Owner = m != null && m.VtableOwner.Length > 0
                ? m.VtableOwner
                : (c != null && c.Owner.Length > 0 ? c.Owner : m?.BaseOwner ?? "");
            row.Keyword = m != null && m.Keyword.Length > 0 ? m.Keyword : c?.Keyword ?? "";
            row.Type = m != null && m.Type.Length > 0 ? m.Type : c?.Type ?? "";
            row.Params = m != null && m.Params.Length > 0 ? m.Params : c?.Params ?? "";
            row.Signature = m != null && m.Signature.Length > 0 ? m.Signature : c?.Signature ?? "";
            if (row.Signature.Length == 0 && row.Name.Length > 0 && row.Params.Length > 0)
            {
                string renderedParams = row.Params == "()" ? "()" : "(" + row.Params + ")";
                row.Signature = (row.Type.Length > 0 ? row.Type + " " : "") + row.Name + renderedParams;
            }

            var tokens = new List<string>();
            if (m != null)
            {
                tokens.AddRange(m.Tokens);
            }

            if (c != null)
            {
                foreach (string token in c.Source.Split('|', StringSplitOptions.RemoveEmptyEntries))
                {
                    bool keep;
                    if (m == null)
                    {
                        keep = true;
                    }
                    else
                    {
                        keep = token switch
                        {
                            "kb-name" => curatedNameUsed || (c.Owner.Length > 0 && m.VtableOwner.Length == 0),
                            "kb-keyword" => c.Keyword.Length > 0 && m.Keyword.Length == 0,
                            "kb-claim" => c.Summary.Length > 0 || ((c.Type.Length > 0 || c.Params.Length > 0 || c.Signature.Length > 0) && m.Type.Length == 0 && m.Params.Length == 0 && m.Signature.Length == 0),
                            "findings" or "curated" => false,
                            _ => false,
                        };
                    }

                    if (keep)
                    {
                        tokens.Add(token);
                    }
                }
            }

            var ordered = new List<string>();
            foreach (string token in TokenOrder)
            {
                if (tokens.Contains(token))
                {
                    ordered.Add(token);
                }
            }

            foreach (string token in tokens)
            {
                if (!AllowedTokens.Contains(token))
                {
                    throw new ToolException("import-ck2al-names: id " + id + " has unknown source token '" + token + "'");
                }

                if (!ordered.Contains(token))
                {
                    ordered.Add(token);
                }
            }

            row.Source = string.Join("|", ordered);
            bool hasMechanicalCSharpName = m != null && m.Name.Length > 0 && (m.Tokens.Contains("ck2net-member") || m.Tokens.Contains("ck2net-native"));
            bool kbClaimUsed = ordered.Contains("kb-claim") && row.Summary.Length > 0;
            bool kbTokenUsed = ordered.Contains("kb-name") || ordered.Contains("kb-keyword") || ordered.Contains("kb-claim");
            if (hasMechanicalCSharpName)
            {
                // A proved C# mechanical name keeps its 1.0 confidence; a KB summary cannot down-rate it.
                row.Confidence = "1.0";
            }
            else if (kbClaimUsed && c != null && c.Confidence.Length > 0)
            {
                row.Confidence = c.Confidence;
            }
            else if (kbTokenUsed && c != null && c.Confidence.Length > 0)
            {
                row.Confidence = c.Confidence;
            }
            else
            {
                row.Confidence = m?.Confidence ?? "";
            }

            row.Provenance = m != null && m.Provenance.Length > 0 ? m.Provenance : c?.Provenance ?? ledgerRow.Address;
            row.Provenance = NormalizeLocator(row.Provenance, ledgerRow.Address);

            Validate(row, ledgerRow);
            if (row.Name.Length > 0 && !names.Add(row.Name))
            {
                throw new ToolException("import-ck2al-names: duplicate name '" + row.Name + "' at id " + row.Id);
            }

            output.Add(row);
        }

        var builder = new StringBuilder();
        builder.Append(Header).Append('\n');
        foreach (OutputRow row in output)
        {
            builder.Append(Ck2AlCsv.Line(new[]
            {
                row.Id.ToString(CultureInfo.InvariantCulture), row.Address, row.Name, row.Role, row.Owner,
                row.Keyword, row.Type, row.Params, row.Signature, row.Summary, row.Source, row.Confidence,
                row.Provenance,
            }));
        }

        rowCount = output.Count;
        return builder.ToString();
    }

    private static void Validate(OutputRow row, LedgerRow ledgerRow)
    {
        string where = "import-ck2al-names: id " + row.Id;
        if (row.Address != ledgerRow.Address)
        {
            throw new ToolException(where + ": address " + row.Address + " differs from the ledger " + ledgerRow.Address);
        }

        if (row.Name.Length > 0 && (!NamePattern.IsMatch(row.Name) || SyntheticPrefix.IsMatch(row.Name)))
        {
            throw new ToolException(where + ": invalid name '" + row.Name + "'");
        }

        if (row.Role.Length > 0 && Array.IndexOf(AllowedRoles, row.Role) < 0)
        {
            throw new ToolException(where + ": invalid role '" + row.Role + "'");
        }

        if (row.Owner.Length > 0 && (!NamePattern.IsMatch(row.Owner) || SyntheticPrefix.IsMatch(row.Owner)))
        {
            throw new ToolException(where + ": invalid owner '" + row.Owner + "'");
        }

        if (row.Keyword.Length > 0 && !KeywordPattern.IsMatch(row.Keyword))
        {
            throw new ToolException(where + ": invalid keyword '" + row.Keyword + "'");
        }

        RequireAscii(where, "type", row.Type, 100, false);
        RequireAscii(where, "params", row.Params, 200, false);
        RequireAscii(where, "signature", row.Signature, 200, true);
        RequireAscii(where, "summary", row.Summary, 160, true);
        if (row.Summary.Length > 0 && BannedText.IsMatch(row.Summary))
        {
            throw new ToolException(where + ": summary contains banned text: " + row.Summary);
        }

        if (row.Signature.Length > 0 && BannedText.IsMatch(row.Signature))
        {
            throw new ToolException(where + ": signature contains banned text: " + row.Signature);
        }

        if (row.Type.Length > 0 && BannedText.IsMatch(row.Type))
        {
            throw new ToolException(where + ": type contains banned text: " + row.Type);
        }

        if (row.Params.Length > 0 && BannedText.IsMatch(row.Params))
        {
            throw new ToolException(where + ": params contains banned text: " + row.Params);
        }

        if (row.Source.Length > 0)
        {
            foreach (string token in row.Source.Split('|'))
            {
                if (!AllowedTokens.Contains(token))
                {
                    throw new ToolException(where + ": unknown source token '" + token + "'");
                }
            }
        }

        if (row.Confidence.Length > 0)
        {
            if (!double.TryParse(row.Confidence, NumberStyles.Float, CultureInfo.InvariantCulture, out double confidence) ||
                !double.IsFinite(confidence) || confidence < 0 || confidence > 1)
            {
                throw new ToolException(where + ": invalid confidence '" + row.Confidence + "'");
            }
        }

        if (row.Provenance.Length > 0 && !LocatorPattern.IsMatch(row.Provenance))
        {
            throw new ToolException(where + ": invalid provenance '" + row.Provenance + "'");
        }
    }

    private static void RequireAscii(string where, string column, string value, int limit, bool scanBanned)
    {
        _ = scanBanned;
        if (value.Length > limit)
        {
            throw new ToolException(where + ": " + column + " exceeds " + limit + " chars");
        }

        foreach (char ch in value)
        {
            if (ch < 0x20 || ch > 0x7e)
            {
                throw new ToolException(where + ": " + column + " is not printable ASCII");
            }
        }
    }

    private static Dictionary<long, OutputRow> LoadCurated(string path, Dictionary<long, LedgerRow> byId, out string? error)
    {
        error = null;
        string text = ToolCommon.ReadText(path).Replace("\r\n", "\n");
        List<List<string>> parsed = Ck2AlCsv.Parse(text);
        if (parsed.Count == 0 || string.Join(",", parsed[0].Select(cell => cell.Trim())) != Header)
        {
            error = "import-ck2al-names: " + path + " does not have the curated names header";
            return new Dictionary<long, OutputRow>();
        }

        var result = new Dictionary<long, OutputRow>();
        long previous = long.MinValue;
        for (int i = 1; i < parsed.Count; i += 1)
        {
            List<string> cells = parsed[i];
            if (cells.Count == 0 || (cells.Count == 1 && cells[0] == ""))
            {
                continue;
            }

            if (cells.Count != Columns.Length)
            {
                error = "import-ck2al-names: " + path + " row " + (i + 1) + " has " + cells.Count + " columns";
                return new Dictionary<long, OutputRow>();
            }

            if (!long.TryParse(cells[0].Trim(), NumberStyles.None, CultureInfo.InvariantCulture, out long id) || !byId.ContainsKey(id))
            {
                error = "import-ck2al-names: " + path + " row " + (i + 1) + " has an unknown id '" + cells[0] + "'";
                return new Dictionary<long, OutputRow>();
            }

            if (id <= previous)
            {
                error = "import-ck2al-names: " + path + " is not strictly ascending by id at " + id;
                return new Dictionary<long, OutputRow>();
            }

            previous = id;
            var row = new OutputRow
            {
                Id = id,
                Address = cells[1].Trim(),
                Name = cells[2].Trim(),
                Role = cells[3].Trim(),
                Owner = cells[4].Trim(),
                Keyword = cells[5].Trim(),
                Type = cells[6].Trim(),
                Params = cells[7].Trim(),
                Signature = cells[8].Trim(),
                Summary = cells[9].Trim(),
                Source = cells[10].Trim(),
                Confidence = cells[11].Trim(),
                Provenance = cells[12].Trim(),
            };
            if (row.Address != byId[id].Address)
            {
                error = "import-ck2al-names: " + path + " id " + id + " address " + row.Address + " differs from the ledger";
                return new Dictionary<long, OutputRow>();
            }

            try
            {
                Validate(row, byId[id]);
            }
            catch (ToolException ex)
            {
                error = ex.Message.Replace("id " + id + ":", "id " + id + " in " + path + ":");
                return new Dictionary<long, OutputRow>();
            }

            result[id] = row;
        }

        return result;
    }

    private static bool IsFieldLike(MemberRow row)
    {
        return row.Exemption.Length == 0 && row.Path.Length > 0 && (row.Source == "runtime" || row.Source == "content");
    }

    private static bool QualifiesForName(MemberRow row)
    {
        if (row.Exemption == "scope-link" || row.Exemption == "container")
        {
            return false;
        }

        if (IsFieldLike(row))
        {
            return true;
        }

        return row.Script.Length > 0 && !row.Script.StartsWith('<') && ScriptTokens(row.Script).Count > 0;
    }

    private static int CountDistinctMembers(List<MemberRow> rows, bool fieldLikeOnly)
    {
        return rows.Where(row => !fieldLikeOnly || IsFieldLike(row))
            .Where(QualifiesForName)
            .Select(row => row.Base + "." + row.Member)
            .Distinct(StringComparer.Ordinal)
            .Count();
    }

    private static MemberRow? ChooseMember(List<MemberRow> witnessRows, string keywordOrder)
    {
        var qualifying = witnessRows.Where(QualifiesForName).ToList();
        if (qualifying.Count == 0)
        {
            return null;
        }

        var distinct = qualifying.Select(row => row.Base + "." + row.Member).Distinct(StringComparer.Ordinal).ToList();
        if (distinct.Count == 1)
        {
            return qualifying.FirstOrDefault(row => row.CsType.Length > 0) ?? qualifying[0];
        }

        if (qualifying.Any(IsFieldLike))
        {
            return null;
        }

        var firstKeyword = keywordOrder.Split('|', StringSplitOptions.RemoveEmptyEntries).FirstOrDefault() ?? "";
        if (firstKeyword.Length == 0)
        {
            return null;
        }

        var matched = qualifying.Where(row => ScriptTokens(row.Script).Contains(firstKeyword)).ToList();
        if (matched.Count == 0)
        {
            return null;
        }

        var matchedNames = matched.Select(row => row.Base + "." + row.Member).Distinct(StringComparer.Ordinal).ToList();
        return matchedNames.Count == 1 ? (matched.FirstOrDefault(row => row.CsType.Length > 0) ?? matched[0]) : null;
    }

    private static bool Writable(MemberRow row)
    {
        return row.Set is "bag" or "hand" or "do" or "raw";
    }

    private static string MemberRole(MemberRow chosen, List<MemberRow> witnessRows, string kbClassName, List<NativeRow>? nativeList)
    {
        if (witnessRows.Any(row => row.Note.Contains("trigger slot", StringComparison.Ordinal) || row.Note.Contains("predicate", StringComparison.Ordinal)))
        {
            return "trigger";
        }

        if (witnessRows.Any(row => row.Note.Contains("effect slot", StringComparison.Ordinal)))
        {
            return "effect";
        }

        if (kbClassName.EndsWith("Trigger", StringComparison.Ordinal))
        {
            return "trigger";
        }

        if (kbClassName.EndsWith("Effect", StringComparison.Ordinal))
        {
            return "effect";
        }

        if (nativeList != null)
        {
            if (nativeList.Any(row => row.Kind == "predicate"))
            {
                return "trigger";
            }

            if (nativeList.Any(row => row.Kind == "command"))
            {
                return "effect";
            }
        }

        if (chosen.Exemption == "command")
        {
            return "effect";
        }

        return "";
    }

    private static string MemberProvenance(MemberRow? chosen, List<MemberRow> rows, string fallback)
    {
        if (chosen != null && RawAddress.IsMatch(chosen.Locator))
        {
            return NormalizeLocator(chosen.Locator, fallback);
        }

        foreach (MemberRow row in rows)
        {
            if (RawAddress.IsMatch(row.Locator))
            {
                return NormalizeLocator(row.Locator, fallback);
            }
        }

        return fallback;
    }
}
