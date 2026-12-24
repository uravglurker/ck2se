using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;

namespace Ck2Net.Surface;

/// <summary>The runner's harness: a full pass over the captured image, a second pass that must be byte-identical.</summary>
internal static class RunnerSelfTest
{
    private const int WitnessCharacter = 606060;

    private const string WitnessEnv = "CK2NET_SAVE_WITNESS";

    private static int _failures;

    internal static int Run(string? directory)
    {
        string folder = ImagePaths.Resolve(directory);
        if (folder.Length == 0 || !File.Exists(Path.Combine(folder, "image.json")))
        {
            string why = folder.Length == 0
                ? "no image capture configured (set CK2NET_IMAGE, or pass --image <dir>)"
                : "no image capture at " + folder + " (set CK2NET_IMAGE, or pass --image <dir>)";
            Console.WriteLine("  skip  " + why);
            HarnessReport.Skip("runner self-test", folder.Length == 0 ? "no image capture configured" : "no image capture at " + folder);
            Console.WriteLine("runner self-test: skip");
            return 0;
        }

        string work = Path.Combine(Path.GetTempPath(), "ck2net-run-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(work);
        try
        {
            RunChecks(folder, work);
        }
        catch (Exception error) when (error is ImageException or IOException or FormatException)
        {
            Check(false, "the runner harness ran: " + error.Message);
        }
        finally
        {
            Directory.Delete(work, recursive: true);
        }

        Console.WriteLine(_failures == 0 ? "runner self-test: ok" : "runner self-test: " + _failures + " failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    private static void RunChecks(string folder, string work)
    {
        using ImageModes.Session session = ImageModes.Open(folder);
        Console.WriteLine("  load " + session.LoadMilliseconds + " ms; table " + session.Host.Rows.Count + " rows");

        var runner = new ImageRunner(session.Host, session.Image, session.Manifest);
        string first = Path.Combine(work, "run-a.csv");
        var watch = Stopwatch.StartNew();
        ImageRunner.RunResult pass = runner.Run(first);
        long passMilliseconds = watch.ElapsedMilliseconds;
        ImageModes.PrintPass(pass, first, passMilliseconds, session.LoadMilliseconds);

        foreach (ImageRunner.KindResult kind in pass.Kinds)
        {
            int entity = session.Host.Rows.EntityId(ImageRunner.BaseOf(kind.Kind));
            int tableRows = entity < 0 ? 0 : session.Host.RowsFor(entity).Count;
            Check(kind.BaseRows == tableRows && kind.Cells == kind.Entities * kind.BaseRows,
                kind.Kind + ": " + kind.BaseRows + " table rows (" + kind.HandRows + " hand) x " +
                kind.Entities.ToString("n0", CultureInfo.InvariantCulture) +
                " entities = " + kind.Cells.ToString("n0", CultureInfo.InvariantCulture) + " cells");
        }

        (string Kind, int Rows, int Hand, int Unavailable)[] shape =
        {
            (ImageRunner.KindCharacter, 76, 0, 529),
            (ImageRunner.KindProvince, 0, 0, 1),
            (ImageRunner.KindTitle, 5, 5, 0),
            (ImageRunner.KindReligion, 3, 3, 0),
            (ImageRunner.KindCulture, 1, 1, 0),
        };
        foreach ((string kindName, int rows, int hand, int unavailable) in shape)
        {
            ImageRunner.KindResult? kind = pass.Kinds.Find(one => one.Kind == kindName);
            Check(kind is not null && kind.BaseRows == rows && kind.HandRows == hand &&
                kind.HandUnavailable == unavailable,
                kindName + " reads " + rows + " row(s) (" + hand + " hand, " + unavailable + " unavailable), got " +
                (kind is null ? "no kind" : kind.BaseRows + " (" + kind.HandRows + " hand, " +
                    kind.HandUnavailable + " unavailable)"));
        }
        long expected = 0;
        foreach (ImageRunner.KindResult kind in pass.Kinds)
            expected += kind.Entities * kind.BaseRows;
        Check(pass.Cells == expected,
            "every cell was evaluated: " + pass.Cells.ToString("n0", CultureInfo.InvariantCulture) + " cells");
        Check(pass.Values + pass.Empty + pass.Refusals + pass.Faults == pass.Cells,
            "each cell answered one way: " + pass.Values.ToString("n0", CultureInfo.InvariantCulture) + " values, " +
            pass.Empty.ToString("n0", CultureInfo.InvariantCulture) + " empty, " +
            pass.Refusals.ToString("n0", CultureInfo.InvariantCulture) + " refused, " +
            pass.Faults.ToString("n0", CultureInfo.InvariantCulture) + " faults");
        Check(pass.Refusals == 0 && pass.Faults == 0,
            "no cell refused or faulted on this image (refusals are a column, not a zero: " +
            pass.Zeros.ToString("n0", CultureInfo.InvariantCulture) + " cells held a real zero)");
        Check(pass.Zeros > 0 && pass.Zeros < pass.Values,
            "a zero is counted as a value, apart from a refusal (" + pass.Zeros.ToString("n0", CultureInfo.InvariantCulture) +
            " zeros of " + pass.Values.ToString("n0", CultureInfo.InvariantCulture) + " values)");

        (string Kind, int Rows, int Definitions, int HandRows, int HandUnavailable)[] definitionShape =
        {
            ("building", 25, 1_029, 0, 2),
            ("law", 39, 233, 0, 0),
            ("trait", 59, 2_038, 0, 0),
            ("government", 24, 22, 0, 0),
            ("religion_modifier", 3, 126, 0, 0),
        };
        foreach ((string kindName, int rows, int definitions, int handRows, int handUnavailable) in definitionShape)
        {
            ImageRunner.KindResult? kind = pass.Kinds.Find(one => one.Kind == kindName);
            Check(kind is not null && kind.Definition is not null && kind.BaseRows == rows &&
                kind.Entities == definitions && kind.HandRows == handRows &&
                kind.HandUnavailable == handUnavailable,
                kindName + " reads its addressed rows over " + definitions.ToString("n0", CultureInfo.InvariantCulture) +
                " definitions of the loaded content set (" + rows + " row(s)), got " + (kind is null
                    ? "no kind"
                    : kind.BaseRows + " row(s) over " + kind.Entities.ToString("n0", CultureInfo.InvariantCulture) +
                      " definition(s)"));
        }

        long fiveCells = 0;
        long definitionCells = 0;
        foreach (ImageRunner.KindResult kind in pass.Kinds)
        {
            if (kind.Definition is null)
                fiveCells += kind.Cells;
            else
                definitionCells += kind.Cells;
        }
        Check(fiveCells == 1_518_267,
            "the five registries still read " + fiveCells.ToString("n0", CultureInfo.InvariantCulture) +
            " cells (1,518,267), the definitions add " + definitionCells.ToString("n0", CultureInfo.InvariantCulture));
        (string Kind, long Cells)[] registryCells =
        {
            (ImageRunner.KindCharacter, 1_480_252),
            (ImageRunner.KindProvince, 0),
            (ImageRunner.KindTitle, 37_415),
            (ImageRunner.KindReligion, 297),
            (ImageRunner.KindCulture, 303),
        };
        foreach ((string kindName, long cells) in registryCells)
        {
            ImageRunner.KindResult? kind = pass.Kinds.Find(one => one.Kind == kindName);
            Check(kind is not null && kind.Cells == cells,
                kindName + " still reads " + cells.ToString("n0", CultureInfo.InvariantCulture) + " cell(s), got " +
                (kind is null ? "no kind" : kind.Cells.ToString("n0", CultureInfo.InvariantCulture)));
        }

        (string Kind, long Referenced, long Matched, long Divergent, long Unreferenced)[] witnessed =
        {
            ("building", 328, 328, 0, 701),
            ("law", 114, 113, 1, 120),
            ("trait", 737, 737, 0, 1_301),
            ("government", 15, 15, 0, 7),
            ("religion_modifier", 31, 31, 0, 95),
        };
        foreach ((string kindName, long referenced, long matched, long divergent, long unreferenced) in witnessed)
        {
            ImageRunner.KindResult? kind = pass.Kinds.Find(one => one.Kind == kindName);
            Check(kind is not null && kind.WitnessReferenced == referenced && kind.WitnessMatched == matched &&
                kind.WitnessDivergent == divergent && kind.WitnessUnreferenced == unreferenced,
                kindName + " witnesses " + matched.ToString("n0", CultureInfo.InvariantCulture) + " of " +
                referenced.ToString("n0", CultureInfo.InvariantCulture) + " save reference(s), " + divergent +
                " divergent, " + unreferenced.ToString("n0", CultureInfo.InvariantCulture) +
                " unreferenced definition(s); got " + (kind is null
                    ? "no kind"
                    : kind.WitnessMatched + " of " + kind.WitnessReferenced + ", " + kind.WitnessDivergent +
                      " divergent, " + kind.WitnessUnreferenced + " unreferenced"));
            Check(kind is not null && (kind.WitnessDivergent == 0 ||
                kind.WitnessExamples.Count == kind.WitnessDivergent),
                kindName + "'s divergent reference(s) are each named: " +
                (kind is null ? "no kind" : string.Join(" | ", kind.WitnessExamples)));
            Check(kind is not null && kind.NamesRead == kind.Entities && kind.NamesRefused == 0,
                kindName + " read a name for every definition: " +
                (kind is null ? "no kind" : kind.NamesRead.ToString("n0", CultureInfo.InvariantCulture) + " of " +
                    kind.Entities.ToString("n0", CultureInfo.InvariantCulture) + ", " + kind.NamesRefused + " refused"));
        }

        ImageRunner.KindResult building = pass.Kinds.Find(one => one.Kind == "building")!;
        ImageRunner.KindResult law = pass.Kinds.Find(one => one.Kind == "law")!;
        ImageRunner.KindResult trait = pass.Kinds.Find(one => one.Kind == "trait")!;
        ImageRunner.KindResult government = pass.Kinds.Find(one => one.Kind == "government")!;
        ImageRunner.KindResult religionModifier = pass.Kinds.Find(one => one.Kind == "religion_modifier")!;
        Check(building.DefinitionNames.Contains("ct_wall_1") && building.DefinitionNames.Contains("nobuilding") &&
            building.DefinitionNames.Contains("ca_wall_q_1"),
            "the building registry carries its own names (ct_wall_1, nobuilding, ca_wall_q_1)");
        Check(law.DefinitionNames.Contains("agnatic_succession") && law.DefinitionNames.Contains("no_decision"),
            "the law registry carries its own names (agnatic_succession, no_decision)");
        Check(government.DefinitionNames.Contains("feudal_government") &&
            government.DefinitionNames.Contains("nogovernment"),
            "the government registry carries its own names (feudal_government, nogovernment)");
        Check(religionModifier.DefinitionNames.Contains("won_holy_war") &&
            religionModifier.DefinitionNames.Contains("lost_crusade"),
            "the religion-modifier registry carries its own names (won_holy_war, lost_crusade)");
        Check(trait.DefinitionOrdinals.Count == 2_038 && trait.DefinitionOrdinals.Contains(1) &&
            trait.DefinitionOrdinals.Contains(2_037),
            "the trait registry's ordinals run 0..2,037: " + trait.DefinitionOrdinals.Count + " distinct");
        Check(building.DefinitionShape is not null &&
            building.DefinitionShape.Contains("Holding 0..8 inside its 0..8 values", StringComparison.Ordinal),
            "the building Holding enum is inside its 0..8 values: " + (building.DefinitionShape ?? "no shape"));
        Check(building.DefinitionShape is not null && building.DefinitionShape.Contains("6 of 6 u8 row(s)"),
            "the building flags answered 0/1: " + (building.DefinitionShape ?? "no shape"));
        Check(government.DefinitionShape is not null &&
            government.DefinitionShape.Contains("17 u8 row(s) are wider, not flags", StringComparison.Ordinal),
            "the government's u8 rows share bitfield bytes and are not claimed as flags: " +
            (government.DefinitionShape ?? "no shape"));

        var unresolvedRegistry = new DefinitionKind("building", "Building", 'b',
            DefinitionKind.BuildingRegistryId, "DAT_14176B730", 0, 0x10, 0x18, 0x368, 0x460,
            "test", 0x20000000);
        string? brokenRefusal = runner.WalkDefinition(unresolvedRegistry, out List<ImageRunner.Entity> brokenEntities);
        Check(brokenRefusal is not null && brokenRefusal.Contains("module global", StringComparison.Ordinal) &&
            brokenEntities.Count == 0,
            "an unresolvable registry refuses with one named line: " + (brokenRefusal ?? "no refusal"));

        Check(DefinitionKind.IdentityRefusal(session.Manifest.BuildSha256, session.Manifest.Ck2alSha256) is null,
            "the manifest's build/CK2AL pair is the one the definition RVAs are pinned to: " +
            session.Manifest.BuildSha256[..12] + "/" + session.Manifest.Ck2alSha256[..12]);
        string? wrongAl = DefinitionKind.IdentityRefusal(session.Manifest.BuildSha256, new string('0', 64));
        Check(wrongAl is not null && wrongAl.Contains("CK2AL", StringComparison.Ordinal),
            "a wrong CK2AL sha256 refuses the definition read: " + (wrongAl ?? "no refusal"));
        string? wrongBuild = DefinitionKind.IdentityRefusal(new string('0', 64), session.Manifest.Ck2alSha256);
        Check(wrongBuild is not null && wrongBuild.Contains("build", StringComparison.Ordinal),
            "a wrong build sha256 refuses the definition read: " + (wrongBuild ?? "no refusal"));

        MembersTable.Row? nativeRow = null;
        foreach (MembersTable.Row row in session.Host.Rows.Rows)
        {
            if (row.Label == "Character.Id")
                nativeRow = row;
        }
        MembersTable.Row? bagRow = null;
        foreach (MembersTable.Row row in session.Host.Rows.BagRows)
        {
            if (row.Label == "Building.Holding")
                bagRow = row;
        }
        Check(nativeRow is not null && bagRow is not null && bagRow.Member >= session.Host.Rows.Count,
            "a bag row has an index above the native table: " +
            (bagRow is null ? "no bag row" : bagRow.Member + " of " + session.Host.Rows.Count));
        if (nativeRow is not null && bagRow is not null &&
            session.Host.TryResolveCharacter(WitnessCharacter, out nint character, out _))
        {
            int nativeCode = session.Host.ReadMember(character, nativeRow.Entity, nativeRow.Member,
                nativeRow.GetWitness, out long nativeValue);
            Check(nativeCode == 1 && nativeValue == WitnessCharacter,
                "BaseRead on a native index still reads its scalar (Character.Id): " + nativeCode + ", " + nativeValue);

            string? buildingRefusal = runner.WalkDefinition(DefinitionKind.All[0], out List<ImageRunner.Entity> buildings);
            Check(buildingRefusal is null && buildings.Count > 0,
                "the building registry resolves for the bag-index test: " + (buildingRefusal ?? buildings.Count + " definition(s)"));
            if (buildingRefusal is null && buildings.Count > 0)
            {
                int bagCode = session.Host.ReadMember(buildings[0].Pointer, bagRow.Entity, bagRow.Member,
                    bagRow.GetWitness, out long bagValue);
                Check(bagCode == -1 && bagValue == 0 && Said(session.Host.Lines, "is not a row of this manifest"),
                    "BaseRead on a bag index refuses by name instead of reading a native slot: " + bagCode);
            }
        }
        else
        {
            Check(false, "the witness character or the rows for the bag-index test were not found");
        }

        CheckCounts(pass, session.Manifest);

        (string Kind, string Ids, long IdCount, long Names, long Nulls)[] agreed =
        {
            (ImageRunner.KindTitle, "Title.Id", 7_483, 6_475, 1_008),
            (ImageRunner.KindReligion, "ReligionInstance.Id", 99, 99, 0),
            (ImageRunner.KindCulture, string.Empty, 0, 303, 0),
            (ImageRunner.KindProvince, "walk", 2_061, 0, 0),
            (ImageRunner.KindCharacter, "Character.Id", 19_477, 0, 0),
        };
        foreach ((string kindName, string ids, long idCount, long names, long nulls) in agreed)
        {
            ImageRunner.KindResult? kind = pass.Kinds.Find(one => one.Kind == kindName);
            string source = kind?.CensusIdSource ?? "no id source";
            bool good = kind is not null && kind.CensusNote is null && kind.CensusIdsEqual == idCount &&
                kind.CensusNamesEqual == names && kind.CensusNamesNull == nulls &&
                kind.CensusIdsDivergent == 0 && kind.CensusNamesDivergent == 0 &&
                (ids.Length == 0 ? kind.CensusIdSource is null : source == ids);
            Check(good,
                kindName + " agrees with the census: " + idCount.ToString("n0", CultureInfo.InvariantCulture) +
                " ids equal from " + (ids.Length == 0 ? "nothing (the census has no id)" : ids) + ", " +
                names.ToString("n0", CultureInfo.InvariantCulture) + " names equal, " +
                nulls.ToString("n0", CultureInfo.InvariantCulture) + " null, 0 divergent; got " +
                (kind is null
                    ? "no kind"
                    : kind.CensusNote ?? ("ids from " + source + " " + kind.CensusIdsEqual + ", names " +
                      kind.CensusNamesEqual + ", " + kind.CensusNamesNull + " null, " +
                      kind.CensusIdsDivergent + "+" + kind.CensusNamesDivergent + " divergent")));
        }

        CheckTitleShapes(session);

        Check(Count(string.Join("\n", session.Host.Lines), "CK2AL id 202256") == 1,
            "the image of record logs exactly one line about the empty-title CK2AL id: " +
            Count(string.Join("\n", session.Host.Lines), "CK2AL id 202256") + " line(s)");

        long cell = session.Manifest.ModuleBase + session.Host.EmptyTitleCellRva;
        string carriedFolder = Path.Combine(work, "manifest-carried");
        Directory.CreateDirectory(carriedFolder);
        string realJson = File.ReadAllText(Path.Combine(folder, "image.json"), Encoding.UTF8);
        File.WriteAllText(Path.Combine(carriedFolder, "image.json"), WithEmptyTitleCell(realJson, cell),
            new UTF8Encoding(false));
        ImageManifest carriedManifest = ImageManifest.Load(carriedFolder);
        Check(carriedManifest.EmptyTitleCell == cell,
            "the carried manifest reads process.empty_title.cell: 0x" +
            (carriedManifest.EmptyTitleCell is long carried ? carried.ToString("x", CultureInfo.InvariantCulture) : "none"));
        var carriedHost = new ImageHost(session.Image, carriedManifest);
        Check(carriedHost.TryReadEmptyTitle(out ulong carriedEmpty) && carriedEmpty != 0,
            "the carried cell is read");
        session.Host.TryReadEmptyTitle(out ulong realEmpty);
        Check(carriedEmpty == realEmpty,
            "the carried cell is the same empty CTitle the id-resolved path reads");
        Check(!Said(carriedHost.Lines, "CK2AL id 202256"),
            "a manifest with the cell logs no empty-title id warning: " +
            (carriedHost.Lines.Count == 0 ? "no lines" : string.Join(" | ", carriedHost.Lines)));

        ImageRunner.KindResult titles = pass.Kinds.Find(one => one.Kind == ImageRunner.KindTitle)!;
        long ranks = 0;
        if (titles.RankHistogram is not null)
        {
            foreach (long count in titles.RankHistogram)
                ranks += count;
        }
        Check(titles.RankHistogram is not null && titles.RankOutOfRange == 0 && ranks == 7_483,
            "every title's rank is on the 0..5 ladder: " + ranks.ToString("n0", CultureInfo.InvariantCulture) +
            " of 7,483 read, " + titles.RankOutOfRange + " outside");
        Check(titles.RankHistogram is not null && titles.RankHistogram[0] == 1_008,
            "rank 0 is exactly the census's no-title count: " +
            (titles.RankHistogram is null
                ? "no histogram"
                : titles.RankHistogram[0].ToString("n0", CultureInfo.InvariantCulture) + " of 1,008"));
        Check(titles.RankSuspect is not null && titles.RankSuspect.Contains("ladder is unmeasured", StringComparison.Ordinal),
            "the pass says the flat rank is unmeasured, not a validated ladder: " + (titles.RankSuspect ?? "no note"));

        string[] kinds =
        {
            ImageRunner.KindCharacter, ImageRunner.KindProvince, ImageRunner.KindTitle,
            ImageRunner.KindReligion, ImageRunner.KindCulture,
        };
        var codes = new List<char>();
        foreach (string kind in kinds)
            codes.Add(ImageRunner.CodeOf(kind));
        Check(codes.Distinct().Count() == kinds.Length,
            "each kind has a cell code of its own (" + string.Concat(codes) + ")");
        Check(ImageRunner.CodeOf(ImageRunner.KindCulture) == 'u' &&
            ImageRunner.CodeOf(ImageRunner.KindCulture) != ImageRunner.CodeOf(ImageRunner.KindCharacter),
            "culture's cell code is 'u', not the character 'c': the two kinds cannot collide");
        var characterCell = new RunFile.Cell('c', 0, 1, 5, 1, 10, 0, 0);
        var cultureCell = new RunFile.Cell('u', 0, 1, 5, 1, 10, 0, 0);
        Check(!characterCell.SameCell(cultureCell),
            "a character cell and a culture cell with the same ord, id and member are different cells");

        long prestige = CellOf(first, WitnessCharacter, "Character.PrestigeMilli");
        long piety = CellOf(first, WitnessCharacter, "Character.PietyMilli");
        Check(prestige == 3979578,
            "the pass reads Character.PrestigeMilli " + prestige + " for character " + WitnessCharacter + " (the save's 3979.578)");
        Check(piety == 2858014,
            "the pass reads Character.PietyMilli " + piety + " for character " + WitnessCharacter + " (the save's 2858.014)");

        string second = Path.Combine(work, "run-b.csv");
        var repeat = Stopwatch.StartNew();
        runner.Run(second);
        long repeatMilliseconds = repeat.ElapsedMilliseconds;
        string firstHash = Hash(first);
        string secondHash = Hash(second);
        Check(firstHash == secondHash,
            "a second full pass is byte-identical (" + firstHash[..16] + "..., " + repeatMilliseconds + " ms)");
        File.Delete(second);

        string members = ImagePaths.MembersManifest;
        string perturbed = Perturb(members, work, "@0x28*@0x1a4:i32", "@0x28*@0x1a8:i32");
        string third = Path.Combine(work, "run-p.csv");
        MembersTable real = session.Host.Rows;
        try
        {
            session.Host.Rows = MembersTable.Load(perturbed);
            var moved = Stopwatch.StartNew();
            runner.Run(third);
            long movedMilliseconds = moved.ElapsedMilliseconds;

            ImageDiff.Result diff = ImageDiff.Compare(new RunFile(first), new RunFile(third));
            ImageDiff.Print(diff, Console.Out);
            Check(diff.Structural is null && diff.Members.Count == 1,
                "moving Prestige's offset changes exactly one member, not the whole table (" + diff.Members.Count + ")");
            if (diff.Members.Count == 1)
            {
                ImageDiff.MemberDiff member = diff.Members[0];
                Check(member.Name == "Character.PrestigeMilli" && member.RowChanged && member.Changed > 0,
                    "the diff names " + member.Name + ", " + member.Changed.ToString("n0", CultureInfo.InvariantCulture) +
                    " cells, and the manifest row: '" + member.LeftPath + "' -> '" + member.RightPath + "'");
                Check(member.Examples.Count > 0 &&
                    member.Examples[0].Contains("id " + WitnessCharacter + ": 3979578 -> 2858014", StringComparison.Ordinal),
                    "the diff names both values for character " + WitnessCharacter + ": " +
                    (member.Examples.Count > 0 ? member.Examples[0] : "no example"));
            }
            Check(movedMilliseconds > 0, "the moved pass took " + movedMilliseconds + " ms");
        }
        finally
        {
            session.Host.Rows = real;
        }
        File.Delete(third);

        RunFile.ImageIdentity identity = new RunFile(first).Identity();
        Check(identity.WorldKey == session.Manifest.WorldKey &&
            identity.ModuleBase == session.Manifest.ModuleBase &&
            identity.IdentitySha256 == session.Manifest.IdentitySha256 &&
            identity.DumpBytes == session.Manifest.DumpBytes &&
            identity.DumpFingerprint == session.Image.Fingerprint(),
            "the run file names its image, contents included: " + identity);

        var forged = new List<(string Name, string Text)>
        {
            ("another identity", Header(identity, new string('0', 64), identity.DumpFingerprint)),
            ("another dump", Header(identity, identity.IdentitySha256, new string('1', 64))),
        };
        foreach ((string name, string text) in forged)
        {
            string path = Path.Combine(work, "run-forged.csv");
            File.WriteAllText(path, text);
            ImageDiff.Result foreignDiff = ImageDiff.Compare(new RunFile(first), new RunFile(path));
            Check(foreignDiff.Structural is not null &&
                foreignDiff.Structural.Contains("different images", StringComparison.Ordinal),
                "a diff with " + name + " is refused, not read as a table edit: " +
                (foreignDiff.Structural ?? "no refusal"));
            File.Delete(path);
        }

        CheckMemberLine();

        string unwired = Perturb(members, work, "@0x28*@0x1a4:i32", "@0x28*@0x1a4:zz");
        string refused = Path.Combine(work, "run-r.csv");
        try
        {
            session.Host.Rows = MembersTable.Load(unwired);
            var broken = Stopwatch.StartNew();
            ImageRunner.RunResult refusedPass = runner.Run(refused);
            long brokenMilliseconds = broken.ElapsedMilliseconds;
            ImageModes.PrintPass(refusedPass, refused, brokenMilliseconds, 0, session.Host.Lines);

            long characterRefusals = 0;
            foreach (ImageRunner.KindResult kind in refusedPass.Kinds)
            {
                if (kind.Kind == ImageRunner.KindCharacter)
                    characterRefusals = kind.Refusals;
            }
            Check(characterRefusals == 19477 && refusedPass.Values == pass.Values - 19477 && refusedPass.Faults == 0,
                "a row the parser cannot walk refuses once per entity: " + characterRefusals.ToString("n0", CultureInfo.InvariantCulture) +
                " refusals, " + refusedPass.Values.ToString("n0", CultureInfo.InvariantCulture) + " other values, 0 faults");
            Check(refusedPass.Zeros <= pass.Zeros,
                "the zeros only leave the value column with the member that refused (" +
                refusedPass.Zeros.ToString("n0", CultureInfo.InvariantCulture) + " from " +
                pass.Zeros.ToString("n0", CultureInfo.InvariantCulture) + "): a refused cell is never a zero");
            Check(Said(session.Host.Lines, "Character.PrestigeMilli") &&
                Said(session.Host.Lines, "unknown terminal type"),
                "the refusal names the member and the reason in the host log");
        }
        finally
        {
            session.Host.Rows = real;
        }
        File.Delete(refused);

        Check(Said(session.Host.Lines, "no implementation for") &&
            Count(string.Join("\n", session.Host.Lines), "are unavailable in an image") == 1,
            "the hand rows the host cannot serve are named once, in one line");
        long unavailableRows = 0;
        foreach (ImageRunner.KindResult kind in pass.Kinds)
            unavailableRows += kind.HandUnavailable;
        Check(unavailableRows == 532 && pass.Cells == expected,
            "the 532 unavailable hand rows are counted, not read: " + unavailableRows +
            " unavailable, " + pass.Cells.ToString("n0", CultureInfo.InvariantCulture) + " cells");
        var unknown = new MembersTable.Row(session.Host.Rows.EntityId("Title"), "Title", "NotAMember", 0,
            string.Empty, MembersTable.AccessHand, "compound");
        Check(!session.Host.Serves(unknown), "a hand row with no implementation is not served");
        int unread = session.Host.ReadRow(unknown, 0, out long unreadValue, out long unreadAddress);
        Check(unread == -1 && unreadValue == 0 && Said(session.Host.Lines, "Title.NotAMember"),
            "reading it refuses by name (" + unread + ") instead of answering a zero");
        var probe = new RunFile(first);
        var handLabels = new List<string>();
        foreach (RunFile.MemberSpec spec in probe.Members().Values)
        {
            if (spec.Index < 0)
                handLabels.Add(spec.Label);
        }
        handLabels.Sort(StringComparer.Ordinal);
        Check(handLabels.Count == 9 && handLabels.Contains("Title.Name") && handLabels.Contains("CultureInstance.Name") &&
            handLabels.Contains("ReligionInstance.Group") && handLabels.Contains("Title.Rank") &&
            handLabels.Contains("Title.Holder") && handLabels.Contains("Title.Province"),
            "the run file names the 9 hand rows the pass read: " + string.Join(", ", handLabels));

        ImageExpectation.Result expectation = ImageExpectation.Run(first, null);
        ImageExpectation.Print(expectation, Console.Out);
        CheckExpectation(expectation);

        File.Delete(first);
    }

    /// <summary>The two title shapes, held by the pass itself: the pass walks pool records.</summary>
    private static void CheckTitleShapes(ImageModes.Session session)
    {
        ImageHost host = session.Host;
        ImageFile image = session.Image;
        ImageManifest manifest = session.Manifest;

        MembersTable.Row? idRow = null, nameRow = null, rankRow = null;
        foreach (MembersTable.Row row in host.Rows.HandRows)
        {
            if (row.Label == "Title.Id") idRow = row;
            if (row.Label == "Title.Name") nameRow = row;
            if (row.Label == "Title.Rank") rankRow = row;
        }
        if (idRow is null || nameRow is null || rankRow is null)
        {
            Check(false, "the title hand rows (Title.Id, Title.Name, Title.Rank) are in the table");
            return;
        }

        if (!host.TryReadEmptyTitle(out ulong empty))
        {
            Check(false, "the empty-title cell is readable, so a no-title record can be told from a title");
            return;
        }

        long records = 0, titled = 0, noTitle = 0;
        long idEqual = 0, idAlias = 0, idNoWord = 0, idFromWord = 0;
        long nameEqual = 0, rankEqual = 0;
        var examples = new List<string>();

        for (long id = 0; id < manifest.TitleCount; ++id)
        {
            long block = id >> 10;
            if (block >= manifest.TitleBlockCount)
                break;
            if (!image.TryReadU64(manifest.TitleBlocks + block * 8, out ulong blockBase, out _) ||
                blockBase == 0)
            {
                continue;
            }
            long record = (long)blockBase + (id & 0x3ff) * ImageRunner.TitleSlotStride;
            if (!image.TryReadU64(manifest.TitleEntries + id * ImageRunner.TitleEntryStride +
                    ImageRunner.TitleEntrySlot, out ulong owner, out _) || (long)owner != record)
            {
                continue;
            }
            if (!image.TryReadU32(record + ImageRunner.TitleSlotMarker, out uint marker, out _) ||
                marker == ImageRunner.TitleMarkerFree)
            {
                continue;
            }
            records++;

            long onRecordWord = host.ReadRow(idRow, (nint)record, out long recordIdWord, out _, out _);
            if (onRecordWord == 1 && recordIdWord == (marker & ImageRunner.TitleIdMask))
                idFromWord++;
            else if (examples.Count < 4)
            {
                examples.Add("record " + id + ": Title.Id answers " + recordIdWord +
                    ", its +0x18 word is " + (marker & ImageRunner.TitleIdMask));
            }

            if (!image.TryReadU64(record + 0x30, out ulong ctitle, out _))
                continue;
            if (ctitle == 0 || ctitle == empty)
            {
                noTitle++;
                continue;
            }
            titled++;

            long onRecord = host.ReadRow(idRow, (nint)record, out long recordId, out _, out _);
            long onCtitle = host.ReadRow(idRow, (nint)(long)ctitle, out long ctitleId, out _, out _);
            long rankOnRecord = host.ReadRow(rankRow, (nint)record, out long rankA, out _, out _);
            long rankOnCtitle = host.ReadRow(rankRow, (nint)(long)ctitle, out long rankB, out _, out _);
            long nameOnRecord = host.ReadRow(nameRow, (nint)record, out _, out string? nameA, out _);
            long nameOnCtitle = host.ReadRow(nameRow, (nint)(long)ctitle, out _, out string? nameB, out _);

            if (nameOnRecord == nameOnCtitle && string.Equals(nameA, nameB, StringComparison.Ordinal))
                nameEqual++;
            else if (examples.Count < 4)
            {
                examples.Add("record " + id + ": name '" + (nameA ?? "null") + "' vs CTitle '" +
                    (nameB ?? "null") + "'");
            }

            if (rankOnRecord == rankOnCtitle && rankA == rankB)
                rankEqual++;
            else if (examples.Count < 4)
            {
                examples.Add("record " + id + ": rank " + rankA + " vs CTitle " + rankB);
            }

            if (onCtitle != 1 || ctitleId < 0)
            {
                idNoWord++;
                continue;
            }
            if (onRecord == 1 && recordId == ctitleId)
                idEqual++;
            else
                idAlias++;
        }

        Check(records == 7_483 && titled == 6_475 && noTitle == 1_008,
            "the pass's pool holds 7,483 records: 6,475 with a CTitle and 1,008 pointing at the empty one");
        Check(idFromWord == 7_483,
            "Title.Id on a record is that record's +0x18 id word on all " + idFromWord + " of 7,483 slots");
        Check(nameEqual == 6_475 && rankEqual == 6_475,
            "Title.Name and Title.Rank read the same through the record and through its CTitle on all " +
            "6,475 titled records (" + nameEqual + " names, " + rankEqual + " ranks)" +
            (examples.Count == 0 ? string.Empty : ": " + string.Join("; ", examples)));
        Check(idEqual == 4_804 && idAlias == 1_613 && idNoWord == 58,
            "Title.Id answers each shape's own id word, split as measured: " + idEqual +
            " own-slot records answer the same id both ways, " + idAlias +
            " shell records answer their slot (their CTitle names another title), " + idNoWord +
            " orphan CTitles carry no id word and answer -1");
    }

    /// <summary>A member line whose path is empty - what a get=call row writes - must parse.</summary>
    private static void CheckMemberLine()    {
        string path = Path.Combine(Path.GetTempPath(), "ck2net-member-" + Guid.NewGuid().ToString("N") + ".csv");
        try
        {
            File.WriteAllText(path,
                "# ck2net image run v1\n" +
                "# image world save-5a17f1c7e000\n" +
                "# image module 0x7ff76b340000 26312704\n" +
                "# image identity " + new string('0', 64) + "\n" +
                "# image dump 1\n" +
                "# member 0 0 1 Character.Id @0x14:i32\n" +
                "# member 0 1 2 Character.Called \n" +
                "# ones\n");
            Dictionary<int, RunFile.MemberSpec> members = new RunFile(path).Members();
            Check(members.Count == 2 && members[1].Path.Length == 0 && members[1].Label == "Character.Called",
                "a member line with an empty path parses (get=call rows have none): " +
                (members.Count == 2 ? "'" + members[1].Label + "' path '" + members[1].Path + "'" : "not read"));
        }
        finally
        {
            File.Delete(path);
        }
    }

    /// <summary>The expectation is only worth what it covers, so the coverage is pinned: a thin run - the map's single committed example.</summary>
    private static void CheckExpectation(ImageExpectation.Result expectation)
    {
        bool perCharacter = expectation.WitnessSource.Contains("per-character", StringComparison.Ordinal);
        if (perCharacter)
        {
            Check(expectation.Members.Count >= 13 && expectation.Covered >= 123_000,
                "the expectation covers this world: " + expectation.Members.Count + " member(s), " +
                expectation.Covered.ToString("n0", CultureInfo.InvariantCulture) + " cell(s) (at least 13 and 123,000)");
        }
        else
        {
            string? configured = Environment.GetEnvironmentVariable(WitnessEnv);
            if (string.IsNullOrEmpty(configured))
            {
                Console.WriteLine(
                    "  skip  no per-character save witness (" + WitnessEnv +
                    " is not set); the expectation compares only " + expectation.WitnessSource);
                HarnessReport.Skip("save expectation coverage",
                    "no per-character save witness (" + WitnessEnv + " is not set)");
            }
            else
            {
                Console.WriteLine(
                    "  skip  per-character save witness '" + configured + "' is absent or unreadable (" +
                    WitnessEnv + " is set); the expectation compares only " + expectation.WitnessSource);
                HarnessReport.Skip("save expectation coverage",
                    "per-character save witness is absent or unreadable: " + configured);
            }
        }

        Check(expectation.Divergent == 0 && expectation.NoAnswer == 0,
            "every covered cell equals the save (" + expectation.Equal.ToString("n0", CultureInfo.InvariantCulture) +
            " equal, " + expectation.Divergent.ToString("n0", CultureInfo.InvariantCulture) + " divergent, " +
            expectation.NoAnswer.ToString("n0", CultureInfo.InvariantCulture) + " with no image answer)");

        (string Name, long Floor)[] pins =
        {
            ("Character.BaseHealth", 19_000),
            ("Character.PietyMilli", 18_000),
            ("Character.PrestigeMilli", 19_000),
            ("Character.WealthQ15", 10_000),
        };
        if (!perCharacter)
            return;

        foreach ((string name, long floor) in pins)
        {
            ImageExpectation.MemberExpectation? member = expectation.Members.Find(one => one.Name == name);
            Check(member is not null && member.Covered >= floor && member.Divergent == 0 && member.NoAnswer == 0,
                name + " is compared, not degraded: " +
                (member is null
                    ? "not in the report"
                    : member.Covered.ToString("n0", CultureInfo.InvariantCulture) + " cells (at least " +
                      floor.ToString("n0", CultureInfo.InvariantCulture) + "), " + member.Divergent + " divergent"));
        }
    }

    /// <summary>The walk's entity counts against the committed corpus's row counts and the capture's registry sizes.</summary>
    private static void CheckCounts(ImageRunner.RunResult pass, ImageManifest manifest)
    {
        foreach (ImageRunner.KindResult kind in pass.Kinds)
        {
            long? declared = kind.Kind switch
            {
                ImageRunner.KindCharacter => manifest.WorldCharacters,
                ImageRunner.KindProvince => manifest.WorldProvinces,
                ImageRunner.KindTitle => manifest.WorldTitles,
                _ => null,
            };
            if (declared is not null)
            {
                Check(kind.Entities == declared.Value,
                    kind.Kind + ": the registry walk found " + kind.Entities.ToString("n0", CultureInfo.InvariantCulture) +
                    " entities, the manifest's world names " + declared.Value.ToString("n0", CultureInfo.InvariantCulture));
            }

            long? corpus = CorpusCount(kind.Kind);
            if (corpus is null)
            {
                Console.WriteLine("  note  no corpus rows for " + kind.Kind + " to check the walk against");
                continue;
            }
            Check(kind.Entities == corpus.Value,
                kind.Kind + ": the registry walk found " + kind.Entities.ToString("n0", CultureInfo.InvariantCulture) +
                " entities, the committed corpus has " + corpus.Value.ToString("n0", CultureInfo.InvariantCulture) + " rows");
        }
    }

    /// <summary>The committed corpus's row count for a kind, or null when the corpus is not here.</summary>
    private static long? CorpusCount(string kind)
    {
        string path = Path.Combine(ImagePaths.RepoRoot(), ImagePaths.CommittedCorpusDirectory, "header.json");
        if (!File.Exists(path))
            return null;
        using var document = System.Text.Json.JsonDocument.Parse(File.ReadAllText(path, Encoding.UTF8));
        foreach (System.Text.Json.JsonElement file in document.RootElement.GetProperty("files").EnumerateArray())
        {
            if (file.GetProperty("name").GetString() == "census-" + kind + ".jsonl")
                return file.GetProperty("rows").GetInt64();
        }
        return null;
    }

    /// <summary>One cell's value, by the member's label.</summary>
    private static long CellOf(string path, long id, string label)
    {
        var file = new RunFile(path);
        Dictionary<int, RunFile.MemberSpec> members = file.Members();
        int index = -1;
        foreach (RunFile.MemberSpec spec in members.Values)
        {
            if (spec.Label == label)
                index = spec.Index;
        }
        foreach (RunFile.Cell cell in file.Cells())
        {
            if (cell.Id == id && cell.Member == index && cell.Code == 1)
                return cell.Value;
        }
        return long.MinValue;
    }

    /// <summary>The manifest with one cell text replaced, in the work folder.</summary>
    private static string Perturb(string members, string work, string from, string to)
    {
        string text = File.ReadAllText(members, Encoding.UTF8);
        if (Count(text, from) != 1)
            throw new ImageException("'" + from + "' appears " + Count(text, from) + " times in " + members);
        string folder = Path.Combine(work, "perturbed-" + Guid.NewGuid().ToString("N")[..8]);
        Directory.CreateDirectory(folder);
        string target = Path.Combine(folder, "members.csv");
        File.WriteAllText(target, text.Replace(from, to, StringComparison.Ordinal), new UTF8Encoding(false));
        string bases = Path.Combine(Path.GetDirectoryName(members)!, "bases.csv");
        File.Copy(bases, Path.Combine(folder, "bases.csv"));
        return target;
    }

    /// <summary>The real manifest with process.empty_title inserted before the process object closes: the field the next capture writes, built without a capture.</summary>
    private static string WithEmptyTitleCell(string json, long cell)
    {
        const string marker = "\"world_pointer\":\"";
        int at = json.IndexOf(marker, StringComparison.Ordinal);
        int close = at < 0 ? -1 : json.IndexOf('}', at);
        if (close < 0)
            throw new ImageException("image.json has no closed process object to carry an empty_title cell");
        string insert = ",\"empty_title\":{\"cell\":\"0x" +
            cell.ToString("x", CultureInfo.InvariantCulture) + "\",\"id\":" + ImageHost.EmptyTitleCellId + "}";
        return json[..close] + insert + json[close..];
    }

    private static int Count(string text, string needle)
    {
        int count = 0;
        int at = 0;
        while ((at = text.IndexOf(needle, at, StringComparison.Ordinal)) >= 0)
        {
            count++;
            at += needle.Length;
        }
        return count;
    }

    /// <summary>A run header naming another image, for the diff's refusal.</summary>
    private static string Header(RunFile.ImageIdentity identity, string identityHash, string fingerprint) =>
        "# ck2net image run v1\n" +
        "# image world " + identity.WorldKey + "\n" +
        "# image module 0x" + identity.ModuleBase.ToString("x", CultureInfo.InvariantCulture) + " " + identity.ModuleSize + "\n" +
        "# image identity " + identityHash + "\n" +
        "# image dump " + identity.DumpBytes + " " + fingerprint + "\n";

    /// <summary>Does any line contain this text.</summary>
    private static bool Said(IReadOnlyList<string> lines, string text)
    {
        foreach (string line in lines)
        {
            if (line.Contains(text, StringComparison.Ordinal))
                return true;
        }
        return false;
    }

    private static string Hash(string path)
    {
        using FileStream stream = File.OpenRead(path);
        return Convert.ToHexStringLower(SHA256.HashData(stream));
    }

    private static void Check(bool condition, string what)
    {
        Console.WriteLine("  " + (condition ? "ok   " : "FAIL ") + " " + what);
        if (!condition)
            _failures++;
    }
}
