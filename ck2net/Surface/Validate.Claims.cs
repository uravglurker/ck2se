using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.Json.Nodes;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal static partial class Validate
{
    /// <summary>One kind's claims, as this file pins them: the row count, the locator the rows must name, the doc spans the claims rest on, the surface the kind is crossed with.</summary>
    private sealed class KindClaim
    {
        internal string Kind = string.Empty;

        internal long Rows;

        /// <summary>The locator form each row must name, printed as the claim's expectation.</summary>
        internal string LocForm = string.Empty;

        /// <summary>The exported type, then - for a definition kind - the live handle.</summary>
        internal Type[] Surface = Array.Empty<Type>();

        internal FieldAnswer[] Fields = Array.Empty<FieldAnswer>();
    }

    /// <summary>What a corpus field's answer is worth.</summary>
    private enum Verdict
    {
        Answered,
        Assumption,
        Contract,
        Gap,
        NotCarried,
        Provenance,
    }

    /// <summary>One corpus field and what the surface does with it.</summary>
    private sealed class FieldAnswer
    {
        internal FieldAnswer(string field, string member, Verdict verdict, string why)
        {
            Field = field;
            Member = member;
            Verdict = verdict;
            Why = why;
        }

        internal string Field { get; }

        internal string Member { get; }

        internal Verdict Verdict { get; }

        internal string Why { get; }

        internal string AnsweringType => Member.Length == 0 ? string.Empty : Member[..Member.IndexOf('.')];

        internal string AnsweringMember => Member.Length == 0 ? string.Empty : Member[(Member.IndexOf('.') + 1)..];
    }

    /// <summary>The pinned table.</summary>
    private static KindClaim[] Claims(Corpus corpus) => new[]
    {
        new KindClaim
        {
            Kind = "character",
            Rows = 19477,
            LocForm = "world+0x100[<ord>]",
            Surface = new[] { typeof(Character) },
            Fields = new[]
            {
                new FieldAnswer("id", "Character.Id", Verdict.Answered,
                    "the generated member at @0x14, the id half of the {type 0x42, id} pair"),
                new FieldAnswer("ord", string.Empty, Verdict.Gap,
                    "no member reads the vector index: a row's slot in world+0x100 is not exposed"),
                new FieldAnswer("name", string.Empty, Verdict.Gap,
                    "Character exposes no name member, and this dump carries no character name"),
                new FieldAnswer("name_state", string.Empty, Verdict.NotCarried,
                    "0 rows carry it: a character has no name, so only a title row can say no-title"),
                new FieldAnswer("loc", string.Empty, Verdict.Provenance,
                    "the row's own registry+offset+ordinal: checked against the citation above, read by no member"),
                new FieldAnswer("src", string.Empty, Verdict.Provenance, "the dumper's method, not world state"),
            },
        },
        new KindClaim
        {
            Kind = "title",
            Rows = 7483,
            LocForm = "titlepool[<ord>]",
            Surface = new[] { typeof(Title) },
            Fields = new[]
            {
                new FieldAnswer("id", "Title.Id", Verdict.Answered,
                    "the pool slot the walk enumerated; the record's own id word is compared to it, and the header records the agreement"),
                new FieldAnswer("ord", "Title.Id", TitleOrdVerdict(corpus),
                    TitleOrdWhy(corpus)),
                new FieldAnswer("name", "Title.Name", Verdict.Answered,
                    "the CTitle's std::string at +0x10, Windows-1252 decoded to UTF-8"),
                new FieldAnswer("name_state", "Title.Name", Verdict.Answered,
                    "in this dump the null names and the no-title rows are the same 1,008 rows, checked one by one; " +
                    "a null name has other causes in general, and the member's null contract is not exercised live"),
                new FieldAnswer("loc", string.Empty, Verdict.Provenance,
                    "the row's own registry+offset+ordinal: checked against the citation above, read by no member"),
                new FieldAnswer("src", string.Empty, Verdict.Provenance, "the dumper's method, not world state"),
            },
        },
        new KindClaim
        {
            Kind = "province",
            Rows = 2061,
            LocForm = "world+0x278[<id>]",
            Surface = new[] { typeof(Province) },
            Fields = new[]
            {
                new FieldAnswer("id", "Province.Pointer", Verdict.Contract,
                    "the handle's payload is the id (ABI entry 17) - a contract, not a census read: no row carries a pointer"),
                new FieldAnswer("ord", "Province.Pointer", Verdict.Contract,
                    "id == ord where the engine's walk makes the array slot the province id, which no row can check"),
                new FieldAnswer("name", string.Empty, Verdict.Gap,
                    "Province exposes no name member; the name is localisation, and the dump carries none"),
                new FieldAnswer("name_state", string.Empty, Verdict.NotCarried,
                    "0 rows carry it: a province has no name to fail reading"),
                new FieldAnswer("loc", string.Empty, Verdict.Provenance,
                    "the row's own registry+offset+ordinal: checked against the citation above, read by no member"),
                new FieldAnswer("src", string.Empty, Verdict.Provenance, "the dumper's method, not world state"),
            },
        },
        new KindClaim
        {
            Kind = "religion",
            Rows = 99,
            LocForm = "religions+0x28[<ord>]",
            Surface = new[] { typeof(Religion), typeof(ReligionInstance) },
            Fields = new[]
            {
                new FieldAnswer("id", "ReligionInstance.Id", Verdict.Answered,
                    "the registry ordinal at +0x100, on the live handle; the definition class Religion has no read member"),
                new FieldAnswer("ord", "ReligionInstance.Id", Verdict.Answered, "id == ord: the flat-list index"),
                new FieldAnswer("name", "ReligionInstance.Name", Verdict.Answered,
                    "the MSVC std::string at +0x1e8, on the live handle"),
                new FieldAnswer("name_state", string.Empty, Verdict.NotCarried,
                    "0 rows carry it: every religion row reads a name, so no row failed the read"),
                new FieldAnswer("loc", string.Empty, Verdict.Provenance,
                    "the row's own registry+offset+ordinal: checked against the citation above, read by no member"),
                new FieldAnswer("src", string.Empty, Verdict.Provenance, "the dumper's method, not world state"),
            },
        },
        new KindClaim
        {
            Kind = "culture",
            Rows = 303,
            LocForm = "cultures:g<group>[<node>]",
            Surface = new[] { typeof(Culture), typeof(CultureInstance) },
            Fields = new[]
            {
                new FieldAnswer("id", string.Empty, Verdict.NotCarried,
                    "every row's id is null: the name is the identity, and the registry keeps no ordinal"),
                new FieldAnswer("ord", string.Empty, Verdict.Gap,
                    "no member exposes the group/node walk order the rows are numbered by"),
                new FieldAnswer("name", "CultureInstance.Name", Verdict.Answered,
                    "the std::string at +0xc0, on the live handle; the definition class Culture has no read member"),
                new FieldAnswer("name_state", string.Empty, Verdict.NotCarried,
                    "0 rows carry it: every culture row reads a name"),
                new FieldAnswer("loc", string.Empty, Verdict.Provenance,
                    "the row's own registry+group+node: checked against the citation above, read by no member"),
                new FieldAnswer("src", string.Empty, Verdict.Provenance, "the dumper's method, not world state"),
            },
        },
    };

    internal static int Run(string? directory)
    {
        string fixture = directory is null
            ? Path.Combine(RepoRoot(), "ck2net", "test", "corpus", FixtureName)
            : Path.GetFullPath(directory);

        Corpus corpus;
        try
        {
            corpus = CorpusLoader.Read(fixture);
        }
        catch (CorpusException error)
        {
            Console.WriteLine("census validation: " + Show(fixture));
            Console.WriteLine("  FAIL  the corpus is refused by the reader before a row is checked: " + error.Message);
            Console.WriteLine("validate: 1 failure(s)");
            return 1;
        }

        Console.WriteLine("census validation: " + Show(fixture));
        Console.WriteLine($"  format {CorpusLoader.ReaderFormat}, {N(corpus.TotalRows)} rows in header.json, " +
            $"{N(corpus.Files.Count)} census files, header.json sha256 {corpus.HeaderSha256}");
        Console.WriteLine($"  COMPLETE {corpus.Complete}, world {Text(corpus.Header, "world.kind")}, " +
            "build sha256 " + Text(corpus.Header, "build.sha256"));

        CheckHeader(corpus);

        KindClaim[] claims = Claims(corpus);
        CheckTableEntries(claims);

        long total = 0;
        foreach (KindClaim claim in claims)
        {
            CorpusFile? file = corpus.Files.FirstOrDefault(f => f.Kind == claim.Kind);
            if (file is null)
            {
                _failures++;
                Console.WriteLine();
                Console.WriteLine("  FAIL  kind " + claim.Kind + ": the header names no census-" + claim.Kind + ".jsonl");
                continue;
            }

            total += file.Rows.Count;
            Console.WriteLine();
            CheckKind(claim, file, corpus);
        }

        CheckCoverage(corpus);

        Console.WriteLine();
        Console.WriteLine(_failures == 0
            ? $"validate: {N(claims.Length)} kinds, {N(total)} rows, 0 failure(s)"
            : $"validate: {N(claims.Length)} kinds, {N(total)} rows, {_failures} failure(s)");
        return _failures == 0 ? 0 : 1;
    }

    /// <summary>The title id-word check from header.json checks{}: the dumper compared each row's masked +0x18 word with the slot index it is written under.</summary>
    private static CorpusCheck? TitleIdWords(Corpus corpus) =>
        corpus.Checks.TryGetValue(CorpusLoader.TitleIdWordsCheck, out CorpusCheck? check) ? check : null;

    private static bool TitleIdWordsProven(Corpus corpus)
    {
        CorpusCheck? check = TitleIdWords(corpus);
        CorpusFile? titles = corpus.Files.FirstOrDefault(f => f.Kind == "title");
        return check is not null && titles is not null && check.Agree == titles.Rows.Count;
    }

    private static Verdict TitleOrdVerdict(Corpus corpus) =>
        TitleIdWordsProven(corpus) ? Verdict.Answered : Verdict.Assumption;

    private static string TitleOrdWhy(Corpus corpus)
    {
        CorpusCheck? check = TitleIdWords(corpus);
        return TitleIdWordsProven(corpus)
            ? "id == ord: the dumper compared every row's masked id word with its slot index, and " +
              "header checks.title_id_words records " + N(check!.Agree) + " of " + N(check.Compared) + " agree"
            : "the dump writes record.id and record.ord from one index, so id == ord cannot fail offline; " +
              "header checks.title_id_words is absent, so the member is not tied to ord by this corpus";
    }

    /// <summary>The header is the corpus's claim about itself: the three world counts are the engine's own.</summary>
    private static void CheckHeader(Corpus corpus)
    {
        var rows = new List<string[]>();
        long sum = 0;
        foreach (CorpusFile file in corpus.Files)
        {
            sum += file.Rows.Count;
            bool hashOk = string.Equals(file.HeaderSha256, file.ActualSha256, StringComparison.Ordinal);
            rows.Add(Row("file " + file.Name,
                "rows and sha256 from header.json",
                $"{N(file.Rows.Count)} rows on disk, {N(file.HeaderRows)} in header.json, sha256 " +
                (hashOk ? "matches" : "is " + Short(file.ActualSha256)),
                file.HeaderRows == file.Rows.Count && hashOk));
        }

        rows.Add(Row("total_rows", N(corpus.TotalRows) + " (header.json)", $"{N(sum)} across the census files",
            sum == corpus.TotalRows));

        JsonObject world = corpus.Header["world"] as JsonObject ?? new JsonObject();
        foreach ((string member, string kind) in new[]
                 { ("characters", "character"), ("provinces", "province"), ("titles", "title") })
        {
            long? engine = CorpusLoader.Number(world, member);
            CorpusFile? file = corpus.Files.FirstOrDefault(f => f.Kind == kind);
            rows.Add(Row("world." + member,
                engine is null ? "present in header.json" : N(engine.Value) + " (engine count)",
                file is null ? "missing" : $"{N(file.Rows.Count)} rows in census-{kind}.jsonl",
                engine is not null && file is not null && engine == file.Rows.Count));
        }

        CorpusCheck? titleCheck = TitleIdWords(corpus);
        rows.Add(Row("checks.title_id_words",
            "the title rows' id words, compared and agreed",
            titleCheck is null
                ? "absent: the header predates the block, so this corpus is not checked"
                : $"{N(titleCheck.Compared)} compared, {N(titleCheck.Agree)} agree",
            titleCheck is null || titleCheck.Agree == titleCheck.Compared));

        Table(new[] { "header", "expected", "observed", "result" }, rows);
        Settle("header", rows);
    }

    /// <summary>One kind's table: what its rows pin, then what the surface answers.</summary>
    private static void CheckKind(KindClaim claim, CorpusFile file, Corpus corpus)
    {
        Stats stats = Measure(file);
        var rows = new List<string[]>();

        rows.Add(Row("rows", N(claim.Rows) + " (pinned)",
            $"{N(file.Rows.Count)} on disk, {N(file.HeaderRows)} in header.json",
            file.Rows.Count == claim.Rows && file.HeaderRows == claim.Rows));

        CheckIds(claim, stats, rows, corpus);
        CheckNames(claim, stats, rows);
        CheckLoc(claim, file, rows);
        CheckSrc(file, stats, rows);

        Console.WriteLine($"== {claim.Kind}: {N(file.Rows.Count)} rows, entity row '{claim.Kind}' in {MembersPath}");
        Table(new[] { "claim", "expected", "observed", "result" }, rows);
        Settle(claim.Kind, rows);

        CheckSurface(claim);
    }

    private sealed class Stats
    {
        internal long Rows;
        internal long NullIds;
        internal long IdMin = long.MaxValue;
        internal long IdMax = long.MinValue;
        internal long IdDistinct;
        internal long IdEqOrd;
        internal long OrdMin = long.MaxValue;
        internal long OrdMax = long.MinValue;
        internal long OrdDistinct;
        internal long Named;
        internal long NullNames;
        internal long NameStateRows;
        internal long NoTitle;
        internal long OtherNameState;

        /// <summary>Rows whose null name and no-title state disagree.</summary>
        internal long NameStateMismatch;

        internal long LocOk;
        internal long SrcOk;
        internal readonly List<string> SrcSamples = new List<string>();
    }

    private static Stats Measure(CorpusFile file)
    {
        var stats = new Stats { Rows = file.Rows.Count };
        var ids = new HashSet<long>();
        var ords = new HashSet<long>();
        foreach (CorpusRow row in file.Rows)
        {
            if (row.Id is long id)
            {
                ids.Add(id);
                stats.IdMin = Math.Min(stats.IdMin, id);
                stats.IdMax = Math.Max(stats.IdMax, id);
                if (id == row.Ord)
                    stats.IdEqOrd++;
            }
            else
            {
                stats.NullIds++;
            }

            ords.Add(row.Ord);
            stats.OrdMin = Math.Min(stats.OrdMin, row.Ord);
            stats.OrdMax = Math.Max(stats.OrdMax, row.Ord);

            if (row.Name is null)
                stats.NullNames++;
            else
                stats.Named++;
            if (row.HasNameState)
                stats.NameStateRows++;
            if (string.Equals(row.NameState, "no-title", StringComparison.Ordinal))
                stats.NoTitle++;
            else if (row.NameState is not null)
                stats.OtherNameState++;

            if ((row.Name is null) != string.Equals(row.NameState, "no-title", StringComparison.Ordinal))
                stats.NameStateMismatch++;

            if (row.Loc is not null)
                stats.LocOk++;

            if (row.Src is not null && SrcKinds.Contains(row.Src, StringComparer.Ordinal))
                stats.SrcOk++;
            else if (stats.SrcSamples.Count < 3)
                stats.SrcSamples.Add(row.At + " says '" + (row.Src ?? "null") + "'");
        }

        stats.IdDistinct = ids.Count;
        stats.OrdDistinct = ords.Count;
        return stats;
    }

    /// <summary>The id rule each kind pins: a character's id is the record's, so its ids are unique and its ord is the vector index.</summary>
    private static void CheckIds(KindClaim claim, Stats stats, List<string[]> rows, Corpus corpus)
    {
        switch (claim.Kind)
        {
            case "character":
                rows.Add(Row("id", "unique, every row carries one",
                    $"{N(stats.IdDistinct)} distinct, {N(stats.NullIds)} null, {N(stats.IdMin)}..{N(stats.IdMax)}",
                    stats.IdDistinct == stats.Rows && stats.NullIds == 0));
                rows.Add(Row("ord", "the vector index: each slot 0..N-1 once",
                    $"{N(stats.OrdMin)}..{N(stats.OrdMax)}, {N(stats.OrdDistinct)} distinct",
                    stats.OrdMin == 0 && stats.OrdMax == stats.Rows - 1 && stats.OrdDistinct == stats.Rows));
                break;

            case "title":
            case "province":
            case "religion":
            {
                long first = claim.Kind == "province" ? 1 : 0;
                long last = first + stats.Rows - 1;
                rows.Add(Row("id", $"{N(first)}..{N(last)} dense: every slot has a row",
                    $"{N(stats.IdMin)}..{N(stats.IdMax)}, {N(stats.IdDistinct)} distinct, {N(stats.NullIds)} null",
                    stats.IdMin == first && stats.IdMax == last && stats.IdDistinct == stats.Rows &&
                    stats.NullIds == 0));
                rows.Add(Row("ord", "the container index, ascending",
                    $"{N(stats.OrdMin)}..{N(stats.OrdMax)}, {N(stats.OrdDistinct)} distinct",
                    stats.OrdMin == first && stats.OrdMax == last && stats.OrdDistinct == stats.Rows));

                if (claim.Kind == "religion")
                    rows.Add(Row("id == ord", "the object's +0x100 equals the walk index",
                        $"{N(stats.IdEqOrd)} rows equal", stats.IdEqOrd == stats.Rows));
                else if (claim.Kind == "title" && TitleIdWordsProven(corpus))
                {
                    CorpusCheck check = TitleIdWords(corpus)!;
                    rows.Add(Row("id == ord", "the record's id word equals the row's index (header checks.title_id_words)",
                        $"{N(stats.IdEqOrd)} rows equal; {N(check.Compared)} id words compared, {N(check.Agree)} agree",
                        check.Compared == stats.Rows && check.Agree == stats.Rows));
                }
                else
                    rows.Add(Assumed("id == ord", "the record's id word equals the row's index",
                        $"{N(stats.IdEqOrd)} rows equal, and the dump cannot contradict it"));
                break;
            }

            case "culture":
                rows.Add(Row("id", "none: the name is the identity",
                    $"{N(stats.NullIds)} null of {N(stats.Rows)}",
                    stats.NullIds == stats.Rows));
                rows.Add(Row("ord", "the walk order: each position once",
                    $"{N(stats.OrdMin)}..{N(stats.OrdMax)}, {N(stats.OrdDistinct)} distinct",
                    stats.OrdMin == 0 && stats.OrdMax == stats.Rows - 1 && stats.OrdDistinct == stats.Rows));
                break;

            default:
                rows.Add(Row("id", "a rule is pinned for every kind", "no rule for '" + claim.Kind + "'", false));
                break;
        }
    }

    /// <summary>The name coverage each kind pins: a character and a province have no name; a title has 6,475 names and 1,008 rows that say name_state: "no-title", never unreadable.</summary>
    private static void CheckNames(KindClaim claim, Stats stats, List<string[]> rows)
    {
        switch (claim.Kind)
        {
            case "character":
            case "province":
                rows.Add(Row("name", "none in this dump",
                    $"{N(stats.NullNames)} null, {N(stats.Named)} named",
                    stats.Named == 0 && stats.NullNames == stats.Rows));
                rows.Add(Row("name_state", "none: no row carries it",
                    $"{N(stats.NameStateRows)} rows carry it",
                    stats.NameStateRows == 0));
                break;

            case "title":
                rows.Add(Row("name", "6,475 named, 1,008 null",
                    $"{N(stats.Named)} named, {N(stats.NullNames)} null",
                    stats.Named == 6475 && stats.NullNames == 1008));
                rows.Add(Row("name_state", "1,008 no-title, 0 unreadable",
                    $"{N(stats.NoTitle)} no-title, {N(stats.OtherNameState)} other, {N(stats.NameStateRows)} rows carry it",
                    stats.NoTitle == 1008 && stats.OtherNameState == 0 && stats.NameStateRows == stats.NoTitle));
                rows.Add(Row("name_state", "in this dump a null name and a no-title state are the same rows",
                    $"{N(stats.NameStateMismatch)} rows differ",
                    stats.NameStateMismatch == 0));
                break;

            case "religion":
            case "culture":
                rows.Add(Row("name", "all named",
                    $"{N(stats.Named)} named, {N(stats.NullNames)} null",
                    stats.Named == stats.Rows && stats.NullNames == 0));
                rows.Add(Row("name_state", "none: every row read a name",
                    $"{N(stats.NameStateRows)} rows carry it",
                    stats.NameStateRows == 0));
                break;
        }
    }

    /// <summary>The locator rule, one row at a time: the registry and offset the doc pins, and - where the registry is indexed by the row's own ordinal - the row's ord.</summary>
    private static void CheckLoc(KindClaim claim, CorpusFile file, List<string[]> rows)
    {
        var bad = new List<string>();
        long misses = 0;
        foreach (CorpusRow row in file.Rows)
        {
            if (LocMatches(claim, row))
                continue;
            misses++;
            if (bad.Count < 3)
                bad.Add(row.At + " names '" + (row.Loc ?? "null") + "'");
        }

        rows.Add(Row("loc", claim.LocForm,
            $"{N(file.Rows.Count - misses)} rows match", misses == 0));
        foreach (string sample in bad)
            rows.Add(Row("loc", "the row names its own registry slot", sample, false));
    }

    private static bool LocMatches(KindClaim claim, CorpusRow row)
    {
        string? loc = row.Loc;
        if (loc is null)
            return false;

        switch (claim.Kind)
        {
            case "character":
                return loc == "world+0x100[" + row.Ord.ToString(Invariant) + "]";
            case "province":
                return loc == "world+0x278[" + row.Ord.ToString(Invariant) + "]";
            case "title":
                return loc == "titlepool[" + row.Ord.ToString(Invariant) + "]";
            case "religion":
                return loc == "religions+0x28[" + row.Ord.ToString(Invariant) + "]";
            case "culture":
            {
                const string prefix = "cultures:g";
                if (!loc.StartsWith(prefix, StringComparison.Ordinal) ||
                    !loc.EndsWith("]", StringComparison.Ordinal))
                    return false;
                int bracket = loc.IndexOf('[', prefix.Length);
                if (bracket <= prefix.Length)
                    return false;
                return long.TryParse(loc[prefix.Length..bracket], NumberStyles.None, Invariant, out _) &&
                       long.TryParse(loc[(bracket + 1)..^1], NumberStyles.None, Invariant, out _);
            }

            default:
                return false;
        }
    }

    private static void CheckSrc(CorpusFile file, Stats stats, List<string[]> rows)
    {
        rows.Add(Row("src", "object-read", $"{N(stats.SrcOk)} of {N(file.Rows.Count)} rows",
            stats.SrcOk == file.Rows.Count));
        foreach (string sample in stats.SrcSamples)
            rows.Add(Row("src", "one of " + string.Join(" / ", SrcKinds), sample, false));
    }
}
