using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;

namespace Ck2Net.Surface;

/// <summary>Two passes over the same image, compared: the cells whose answer moved, grouped by member, each naming the member, the entities, both values.</summary>
internal static class ImageDiff
{
    private const int ExamplesPerMember = 10;

    internal sealed class MemberDiff
    {
        internal int Index;

        internal string Name = string.Empty;

        internal string LeftPath = string.Empty;

        internal string RightPath = string.Empty;

        internal int LeftWitness;

        internal int RightWitness;

        internal bool RowChanged;

        internal long Changed;

        internal List<string> Examples = new();

        internal bool OnlyRowChanged => RowChanged && Changed == 0;
    }

    internal sealed class Result
    {
        internal List<MemberDiff> Members = new();

        internal string? Structural;

        internal long Changed;

        internal long Cells;

        internal int RowsChanged => Members.Count(member => member.RowChanged);

        internal bool Identical => Structural is null && Changed == 0;
    }

    internal static Result Compare(RunFile left, RunFile right)
    {
        var result = new Result();

        RunFile.ImageIdentity leftImage = left.Identity();
        RunFile.ImageIdentity rightImage = right.Identity();
        if (!leftImage.SameAs(rightImage))
        {
            result.Structural = "the runs come from different images: " + leftImage + " against " + rightImage;
            return result;
        }

        Dictionary<int, RunFile.MemberSpec> leftMembers = left.Members();
        Dictionary<int, RunFile.MemberSpec> rightMembers = right.Members();
        var memberDiffs = new Dictionary<int, MemberDiff>();

        var indexes = new SortedSet<int>(leftMembers.Keys);
        indexes.UnionWith(rightMembers.Keys);
        foreach (int index in indexes)
        {
            leftMembers.TryGetValue(index, out RunFile.MemberSpec? leftRow);
            rightMembers.TryGetValue(index, out RunFile.MemberSpec? rightRow);
            if (leftRow is null || rightRow is null)
            {
                result.Structural = "member " + index + " exists in one pass only";
                return result;
            }

            bool changed = leftRow.Path != rightRow.Path || leftRow.Witness != rightRow.Witness ||
                leftRow.Entity != rightRow.Entity;
            if (!changed)
                continue;

            var diff = new MemberDiff
            {
                Index = index,
                Name = leftRow.Label,
                LeftPath = leftRow.Path,
                RightPath = rightRow.Path,
                LeftWitness = leftRow.Witness,
                RightWitness = rightRow.Witness,
                RowChanged = true,
            };
            memberDiffs[index] = diff;
            result.Members.Add(diff);
        }

        using IEnumerator<RunFile.Cell> a = left.Cells().GetEnumerator();
        using IEnumerator<RunFile.Cell> b = right.Cells().GetEnumerator();
        while (true)
        {
            bool hasA = a.MoveNext();
            bool hasB = b.MoveNext();
            if (!hasA && !hasB)
                break;
            if (hasA != hasB)
            {
                result.Structural = "one pass ends before the other";
                break;
            }

            RunFile.Cell leftCell = a.Current;
            RunFile.Cell rightCell = b.Current;
            result.Cells++;
            if (!leftCell.SameCell(rightCell))
            {
                result.Structural = "the passes diverge at cell " + result.Cells + ": " +
                    Describe(leftCell) + " against " + Describe(rightCell);
                break;
            }

            if (leftCell.Code == rightCell.Code && leftCell.Value == rightCell.Value)
                continue;

            result.Changed++;
            if (!memberDiffs.TryGetValue(leftCell.Member, out MemberDiff? diff))
            {
                leftMembers.TryGetValue(leftCell.Member, out RunFile.MemberSpec? spec);
                diff = new MemberDiff { Index = leftCell.Member, Name = spec?.Label ?? "member " + leftCell.Member };
                memberDiffs[leftCell.Member] = diff;
                result.Members.Add(diff);
            }
            diff.Changed++;
            if (diff.Examples.Count < ExamplesPerMember)
            {
                diff.Examples.Add(
                    RunFile.KindName(leftCell.Kind) + " ord " + leftCell.Ord + " id " + leftCell.Id + ": " +
                    Answer(leftCell) + " -> " + Answer(rightCell));
            }
        }

        result.Members.Sort((one, other) => one.Index.CompareTo(other.Index));
        return result;
    }

    internal static void Print(Result result, TextWriter output)
    {
        if (result.Structural is not null)
        {
            output.WriteLine("diff: the runs cannot be paired: " + result.Structural);
            return;
        }

        if (result.Members.Count == 0)
        {
            output.WriteLine("diff: identical (" + result.Cells.ToString("n0", CultureInfo.InvariantCulture) + " cells)");
            return;
        }

        foreach (MemberDiff member in result.Members)
        {
            output.WriteLine("member " + member.Name + " (" + member.Index + "): " +
                member.Changed.ToString("n0", CultureInfo.InvariantCulture) + " cell(s) changed" +
                (member.RowChanged ? ", the manifest row changed" : string.Empty));
            if (member.RowChanged)
            {
                output.WriteLine("  row: " + member.LeftPath + " (witness " + member.LeftWitness + ") -> " +
                    member.RightPath + " (witness " + member.RightWitness + ")");
            }
            foreach (string example in member.Examples)
                output.WriteLine("  " + example);
            if (member.Changed > member.Examples.Count)
            {
                output.WriteLine("  ... " + (member.Changed - member.Examples.Count)
                    .ToString("n0", CultureInfo.InvariantCulture) + " more");
            }
        }

        output.WriteLine("diff: " + result.Changed.ToString("n0", CultureInfo.InvariantCulture) + " cell(s) in " +
            result.Members.Count + " member(s), " + result.RowsChanged + " manifest row(s), of " +
            result.Cells.ToString("n0", CultureInfo.InvariantCulture) + " compared");
    }

    private static string Answer(in RunFile.Cell cell) => cell.Code switch
    {
        1 => cell.Value.ToString(CultureInfo.InvariantCulture),
        0 => "empty",
        -1 => "refused",
        -2 => "fault",
        _ => "code " + cell.Code,
    };

    private static string Describe(in RunFile.Cell cell) =>
        RunFile.KindName(cell.Kind) + " ord " + cell.Ord + " member " + cell.Member;
}
