using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using Ck2Net.Api;

namespace Ck2Net.Surface;

/// <summary>The image harness: the ABI table served from a memory image instead of the live process, and the proof that ck2net's own members read it.</summary>
internal static unsafe partial class ImageSelfTest
{
    private const int WitnessCharacter = 606060;

    private const string MembersPath = "ck2net/gen/base/members.csv";

    private const string SaveMapPath = "ck2net/data/save-member-map.csv";

    private const string CorpusDirectory = ImagePaths.CommittedCorpusDirectory;

    private static int _failures;

    internal static int Run(string? directory)
    {
        CheckExpectationMapping();
        CheckExpectationAccounting();

        string folder = ImagePaths.Resolve(directory);
        if (folder.Length == 0 || !File.Exists(Path.Combine(folder, "image.json")))
        {
            string why = folder.Length == 0
                ? "no image capture configured (set CK2NET_IMAGE, or pass --image <dir>)"
                : "no image capture at " + folder + " (set CK2NET_IMAGE, or pass --image <dir>)";
            Console.WriteLine("  skip  " + why);
            HarnessReport.Skip("image self-test", folder.Length == 0 ? "no image capture configured" : "no image capture at " + folder);
            if (_failures > 0)
                return Report();
            Console.WriteLine("image self-test: skip");
            return 0;
        }

        ImageFile? image = Load(folder, out ImageManifest? manifest);
        if (image is not null && manifest is not null)
        {
            try
            {
                using (image)
                    CheckWorld(image, manifest);
            }
            catch (ImageException error)
            {
                Check(false, "the image harness ran: " + error.Message);
            }
        }

        return Report();
    }

    /// <summary>The expectation's verdict on a deliberately wrong map: WealthQ15 joined to the piety key must diverge and name the member, the character, both values.</summary>
    private static void CheckExpectationMapping()
    {
        string folder = Path.Combine(Path.GetTempPath(), "ck2net-expect-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try
        {
            string run = Path.Combine(folder, "run.csv");
            File.WriteAllText(run,
                "# member 0 0 19740 Character.WealthQ15 @0x28*0x1b4:i64\n" +
                "# member 0 1 19741 Character.Father @0x28*0xc0:i64\n" +
                "c,0,606060,0,1,100,0x0,0x0\n");
            string witness = Path.Combine(folder, "witness.csv");
            File.WriteAllText(witness,
                "character,save_key,raw,decoded,form,line\n" +
                "606060,piety,0.100,10000,int32 thousandths,316282\n" +
                "606060,wealth,100,100,int64 Q15,316283\n");

            string wrong = Path.Combine(folder, "map-wrong.csv");
            File.WriteAllText(wrong, MapText("piety", "int32 thousandths", "L316282"));
            string right = Path.Combine(folder, "map-right.csv");
            File.WriteAllText(right, MapText("wealth", "int64 Q15", "L316283"));

            var rowText = new StringWriter { NewLine = "\n" };
            ImageExpectation.Result caught = ImageExpectation.Run(run, witness, wrong, rowText);
            Check(caught.Members.Count == 1 && caught.Divergent == 1 && caught.Equal == 0,
                "a wrong map (WealthQ15 -> piety) diverges: " + caught.Divergent + " divergent, " + caught.Equal + " equal");
            string[] lines = rowText.ToString().Split('\n', StringSplitOptions.RemoveEmptyEntries);
            Check(lines.Length == 2 && lines[0] == "kind,ord,id,member,verdict,image,save,map_line,save_line,evidence" &&
                lines[1].Contains("Character.WealthQ15,divergent,100,10000", StringComparison.Ordinal),
                "one row per (character, member) carries its verdict: " +
                (lines.Length > 1 ? lines[1] : "(no row)"));
            string example = caught.Members.Count == 1 && caught.Members[0].Examples.Count > 0
                ? caught.Members[0].Examples[0]
                : string.Empty;
            Check(example.Contains("Character.WealthQ15", StringComparison.Ordinal) &&
                example.Contains("606060", StringComparison.Ordinal) &&
                example.Contains("image 100", StringComparison.Ordinal) &&
                example.Contains("save 10000", StringComparison.Ordinal) &&
                example.Contains("decomp/all/", StringComparison.Ordinal) &&
                example.Contains("save:L316282", StringComparison.Ordinal),
                "the divergence names the member, the character, both values, its locator and the save line: " + example);

            Check(caught.NotCovered.Exists(one => one.Contains("Father", StringComparison.Ordinal)),
                "a not-carried member the pass carries is listed as not covered");
            Check(caught.NotCovered.Exists(one => one.Contains("Abdicate", StringComparison.Ordinal)),
                "a not-carried member the pass has no row for is still not covered, not not-read");
            Check(!caught.NotRead.Exists(one => one.Contains("Abdicate", StringComparison.Ordinal)),
                "Abdicate is not listed as not read");
            Check(caught.NotRead.Exists(one => one.Contains("MonthlyIncome", StringComparison.Ordinal)),
                "a carried, comparable member the pass has no row for is listed as not read (the live pass's job)");
            Check(caught.MapMembers == 4 &&
                caught.Members.Count + caught.NotCovered.Count + caught.NotComparable.Count +
                caught.NotRead.Count == caught.MapMembers,
                "the four lists account for every map member: " + caught.Members.Count + " compared, " +
                caught.NotCovered.Count + " not covered, " + caught.NotComparable.Count + " not comparable, " +
                caught.NotRead.Count + " not read, " + caught.MapMembers + " in the map");

            ImageExpectation.Result ok = ImageExpectation.Run(run, witness, right);
            Check(ok.Members.Count == 1 && ok.Equal == 1 && ok.Divergent == 0,
                "the right map (WealthQ15 -> wealth, Q15) is equal: " + ok.Equal + " equal, " + ok.Divergent + " divergent");

            string duplicate = Path.Combine(folder, "map-dup.csv");
            File.WriteAllText(duplicate, MapText("wealth", "int64 Q15", "L316283") +
                "character,WealthQ15,wealth,carried,int64 Q15,,decomp/all/0x1406DB670_FUN_1406db670.c#L2361\n");
            bool refused = false;
            try
            {
                ImageExpectation.Run(run, witness, duplicate);
            }
            catch (ImageException error)
            {
                refused = error.Message.Contains("mapped twice", StringComparison.Ordinal);
            }
            Check(refused, "a duplicate map row for one member is refused by name, not silently overwritten");
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }

    /// <summary>The four counts and their sum, against the committed map: a run that carries every map member must put each row in exactly one list.</summary>
    private static void CheckExpectationAccounting()
    {
        string folder = Path.Combine(Path.GetTempPath(), "ck2net-expect-all-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(folder);
        try
        {
            string mapPath = Path.Combine(ImagePaths.RepoRoot(), SaveMapPath);
            if (!File.Exists(mapPath))
            {
                Check(false, "the committed save map is present at " + SaveMapPath);
                return;
            }
            List<string[]> map = MembersTable.ParseCsv(File.ReadAllText(mapPath, Encoding.UTF8));
            string[] header = map[0];
            int entityColumn = Array.IndexOf(header, "entity");
            int memberColumn = Array.IndexOf(header, "member");
            int kindColumn = Array.IndexOf(header, "kind");
            if (entityColumn < 0 || memberColumn < 0 || kindColumn < 0)
            {
                Check(false, "the map has entity/member/kind columns");
                return;
            }

            var run = new StringBuilder();
            int index = 0;
            long rows = 0;
            for (int line = 1; line < map.Count; ++line)
            {
                string[] row = map[line];
                if (row.Length <= kindColumn || row[entityColumn] != "character" ||
                    row[memberColumn] == "-" || row[kindColumn] == "key")
                    continue;
                run.Append("# member 0 ").Append(index++).Append(" 0 Character.")
                   .Append(row[memberColumn]).Append(" -\n");
                ++rows;
            }
            Check(rows == 634, "the committed map names 634 character members (" + rows + ")");

            string runPath = Path.Combine(folder, "run.csv");
            File.WriteAllText(runPath, run.ToString());
            string witness = Path.Combine(folder, "witness.csv");
            File.WriteAllText(witness, "character,save_key,raw,decoded,form,line\n");

            ImageExpectation.Result all = ImageExpectation.Run(runPath, witness, mapPath);
            long sum = all.Members.Count + all.NotCovered.Count + all.NotComparable.Count + all.NotRead.Count;
            Check(all.MapMembers == rows && sum == all.MapMembers,
                "every map member is in exactly one list: " + all.Members.Count + " compared, " +
                all.NotCovered.Count + " not covered, " + all.NotComparable.Count + " not comparable, " +
                all.NotRead.Count + " not read, " + all.MapMembers + " in the map");
            Check(all.Members.Count == 14 && all.NotCovered.Count == 591 &&
                all.NotComparable.Count == 29 && all.NotRead.Count == 0,
                "the map's split is 14 compared, 591 not covered, 29 not comparable, 0 not read (got " +
                all.Members.Count + "/" + all.NotCovered.Count + "/" + all.NotComparable.Count + "/" +
                all.NotRead.Count + ")");
        }
        finally
        {
            Directory.Delete(folder, true);
        }
    }

    /// <summary>The map the wrong-mapping check runs: WealthQ15 on one key, Father and Abdicate not carried (one in the run, one not), MonthlyIncome carried but absent from the run.</summary>
    private static string MapText(string wealthKey, string wealthTransform, string saveLine) =>
        "entity,member,save_key,kind,transform,example,evidence\n" +
        "character,WealthQ15," + wealthKey + ",carried," + wealthTransform + ",\"606060: 0.100 -> 10000 (" + saveLine +
        ")\",decomp/all/0x1406DB670_FUN_1406db670.c#L2361\n" +
        "character,Father,,not-carried,,,decomp/all/0x1406DB670_FUN_1406db670.c#L15\n" +
        "character,Abdicate,,not-carried,,,decomp/all/0x1405B07A0_FUN_1405b07a0.c#L91\n" +
        "character,MonthlyIncome,eypi,carried,int64 Q15 in YEARLY units,,decomp/all/0x1406DB670_FUN_1406db670.c#L463\n";

    private static int Report()
    {
        Console.WriteLine(_failures == 0 ? "image self-test: ok" : "image self-test: " + _failures + " failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    private static void Check(bool condition, string what)
    {
        Console.WriteLine("  " + (condition ? "ok   " : "FAIL ") + " " + what);
        if (!condition)
            _failures++;
    }
}
