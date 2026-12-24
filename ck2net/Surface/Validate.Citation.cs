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
    /// <summary>The corpus fields first, one verdict each, then every public member of the kind's type that answers none of them.</summary>
    private static void CheckSurface(KindClaim claim)
    {
        long answered = claim.Fields.Count(f => f.Verdict == Verdict.Answered && MemberExists(claim, f));
        long assumption = claim.Fields.Count(f => f.Verdict == Verdict.Assumption && MemberExists(claim, f));
        long contract = claim.Fields.Count(f => f.Verdict == Verdict.Contract && MemberExists(claim, f));
        long gaps = claim.Fields.Count(f => f.Verdict == Verdict.Gap);
        long notCarried = claim.Fields.Count(f => f.Verdict == Verdict.NotCarried);
        long provenance = claim.Fields.Count(f => f.Verdict == Verdict.Provenance);

        Console.WriteLine($"  -- corpus fields: {N(claim.Fields.Length)} ({N(answered)} answered, " +
            $"{N(assumption)} assumption, {N(contract)} contract, {N(gaps)} gap, " +
            $"{N(notCarried)} not carried by this kind, {N(provenance)} provenance)");
        var fields = new List<string[]>();
        foreach (FieldAnswer field in claim.Fields)
        {
            fields.Add(new[]
            {
                field.Field,
                field.Member.Length == 0 ? "-" : field.Member,
                MemberExists(claim, field) ? VerdictName(field.Verdict) : "member-missing",
                field.Why,
            });
        }

        Table(new[] { "corpus field", "member", "verdict", "why" }, fields);
        foreach (FieldAnswer field in claim.Fields.Where(f => f.Verdict == Verdict.Gap))
            Console.WriteLine($"     gap          {field.Field}: {field.Why}");
        foreach (FieldAnswer field in claim.Fields.Where(f => f.Verdict == Verdict.NotCarried))
            Console.WriteLine($"     not-carried  {field.Field}: {field.Why}");
        foreach (FieldAnswer field in claim.Fields.Where(f => f.Verdict == Verdict.Assumption))
            Console.WriteLine($"     assumption   {field.Field}: {field.Why}");

        var reflected = new HashSet<string>(StringComparer.Ordinal);
        foreach (Type type in claim.Surface)
        {
            List<Member> members = PublicMembers(type);
            foreach (Member member in members)
                reflected.Add(member.Name);

            var answeredNames = new HashSet<string>(
                claim.Fields
                    .Where(f => f.Verdict == Verdict.Answered && f.AnsweringType == type.Name &&
                        MemberExists(claim, f))
                    .Select(f => f.AnsweringMember),
                StringComparer.Ordinal);

            Console.WriteLine($"  -- surface {type.FullName} ({TypeKind(type)}): {N(members.Count)} public members, " +
                $"{N(answeredNames.Count)} answer a corpus field");
            List<Member> unvalidated = members.Where(m => !answeredNames.Contains(m.Name)).ToList();
            Console.WriteLine($"  -- unvalidated by this dump ({N(unvalidated.Count)} of {N(members.Count)}): " +
                "no corpus row carries what these read");
            foreach (Member member in unvalidated)
                Console.WriteLine("     unvalidated  " + member.Shape);
        }

        CheckManifest(claim, reflected);
    }

    /// <summary>The guard on the table's one judgement: a member it names must exist on the type it names it on, or the kind fails.</summary>
    private static void CheckTableEntries(KindClaim[] claims)
    {
        Console.WriteLine();
        Console.WriteLine("  guard: every member the table names exists on the type it names");

        foreach (string failure in TableEntryFailures(claims))
        {
            _failures++;
            Console.WriteLine("  FAIL  " + failure);
        }

        KindClaim probeClaim = claims[0];
        FieldAnswer probeField = probeClaim.Fields.First(f => f.Member.Length > 0);
        string bogus = probeField.AnsweringType + ".NoSuchMember";
        var broken = new KindClaim
        {
            Kind = probeClaim.Kind,
            Rows = probeClaim.Rows,
            LocForm = probeClaim.LocForm,
            Surface = probeClaim.Surface,
            Fields = probeClaim.Fields
                .Select(f => f == probeField ? new FieldAnswer(f.Field, bogus, f.Verdict, f.Why) : f)
                .ToArray(),
        };

        List<string> probe = TableEntryFailures(new[] { broken });
        bool caught = probe.Count == 1 &&
            probe[0].Contains(bogus, StringComparison.Ordinal) &&
            probe[0].Contains(probeClaim.Kind, StringComparison.Ordinal) &&
            probe[0].Contains(probeField.Field, StringComparison.Ordinal);
        Console.WriteLine($"  {(caught ? "ok  " : "FAIL")}  a table entry naming a missing member is caught: " +
            (probe.Count == 0 ? "nothing reported for " + bogus : probe[0]));
        if (!caught)
            _failures++;
    }

    /// <summary>The failures the table's member names would cause, one line each, naming kind, field and member.</summary>
    private static List<string> TableEntryFailures(KindClaim[] claims)
    {
        var failures = new List<string>();
        foreach (KindClaim claim in claims)
        {
            foreach (FieldAnswer field in claim.Fields.Where(f => f.Member.Length > 0))
            {
                Type? type = claim.Surface.FirstOrDefault(t => t.Name == field.AnsweringType);
                if (type is null)
                {
                    failures.Add($"{claim.Kind} {field.Field}: the table names type '{field.AnsweringType}', " +
                        "which is not one of the kind's surface types");
                }
                else if (!MemberExists(claim, field))
                {
                    failures.Add($"{claim.Kind} {field.Field}: the table names '{field.Member}', " +
                        $"which is no public member of {type.FullName}");
                }
            }
        }

        return failures;
    }

    /// <summary>Does the member a field answer names exist?</summary>
    private static bool MemberExists(KindClaim claim, FieldAnswer field)
    {
        if (field.Member.Length == 0)
            return true;

        Type? type = claim.Surface.FirstOrDefault(t => t.Name == field.AnsweringType);
        return type is not null &&
            PublicMembers(type).Any(m => string.Equals(m.Name, field.AnsweringMember, StringComparison.Ordinal));
    }

    /// <summary>That kind's rows in the manifest: how many name a member, how many are generated, hand or exempt, and how many named rows reflection does not carry.</summary>
    private static void CheckManifest(KindClaim claim, HashSet<string> reflected)
    {
        string path = Path.Combine(RepoRoot(), MembersPath.Replace('/', Path.DirectorySeparatorChar));
        if (!File.Exists(path))
        {
            Console.WriteLine("  -- " + MembersPath + ": missing, so no manifest row is crossed");
            return;
        }

        string[] lines = File.ReadAllLines(path, Encoding.UTF8);
        string[] head = SplitCsv(lines[0]);
        int entity = Array.IndexOf(head, "entity");
        int member = Array.IndexOf(head, "member");
        int access = Array.IndexOf(head, "access");
        int status = Array.IndexOf(head, "status");

        long total = 0, named = 0, noMember = 0, generated = 0, hand = 0, exempt = 0, carried = 0;
        var absent = new List<string>();
        for (int i = 1; i < lines.Length; i++)
        {
            if (lines[i].Length == 0)
                continue;
            string[] cells = SplitCsv(lines[i]);
            if (Cell(cells, entity) != claim.Kind)
                continue;

            total++;
            string name = Cell(cells, member);
            string how = Cell(cells, access);
            if (name.Length == 0)
                noMember++;
            else
            {
                named++;
                if (reflected.Contains(name))
                    carried++;
                else if (absent.Count < 5)
                    absent.Add(name);
            }

            if (how == "hand")
                hand++;
            else if (how == "get+set")
                generated++;
            if (Cell(cells, status) == "exempt")
                exempt++;
        }

        var rows = new List<string[]>
        {
            new[] { "rows", N(total), "every '" + claim.Kind + "' row in the manifest" },
            new[] { "named member", N(named), "rows that name a member the surface could carry" },
            new[] { "no member", N(noMember), "rows with an empty member column (script keys, exempt fields)" },
            new[] { "generated", N(generated), "access get+set: the generator emits the member" },
            new[] { "hand", N(hand), "access hand: the hand partial declares the member" },
            new[] { "exempt", N(exempt), "status exempt: no member, and the manifest says why" },
            new[] { "not reflected", N(named - carried), "named rows reflection does not carry" },
        };

        Console.WriteLine($"  -- {MembersPath} rows for entity '{claim.Kind}':");
        Table(new[] { "manifest", "count", "what" }, rows);
        if (absent.Count > 0)
            Console.WriteLine("     e.g. " + string.Join(", ", absent) + (named - carried > absent.Count ? ", ..." : string.Empty));
    }

    /// <summary>The corpus header must carry exactly the five census files this table validates: a kind the header names and this table does not is a kind nobody validated.</summary>
    private static void CheckCoverage(Corpus corpus)
    {
        List<string> extra = corpus.Files
            .Where(f => !CensusKinds.Contains(f.Kind, StringComparer.Ordinal))
            .Select(f => f.Name)
            .ToList();
        if (extra.Count == 0)
            return;

        _failures++;
        Console.WriteLine("  FAIL  kinds: the corpus carries files this table does not validate: " +
            string.Join(", ", extra));
    }

    private static string[] Row(string claim, string expected, string observed, bool ok) =>
        new[] { claim, expected, observed, ok ? "ok" : "FAIL" };

    /// <summary>A claim the dump carries but cannot test: printed, never counted as a pass.</summary>
    private static string[] Assumed(string claim, string expected, string observed) =>
        new[] { claim, expected, observed, "assumption" };
}
