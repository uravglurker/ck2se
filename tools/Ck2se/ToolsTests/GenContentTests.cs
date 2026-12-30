using System;
using System.IO;
using Ck2se.Tools;

namespace Ck2se.ToolsTests;

internal static class GenContentTests
{
    private static readonly string[] Sources =
    {
        "ck2net/gen/kinds.csv",
        "ck2net/gen/fields.csv",
        "ck2net/gen/enums.csv",
        "ck2net/gen/base/bases.csv",
    };

    private static string MakeTree()
    {
        string repo = ToolCommon.FindRepoRoot();
        string root = Temp.Dir("ck2content-");
        foreach (string relative in Sources)
        {
            Temp.Write(Path.Combine(root, relative), Temp.Read(Path.Combine(repo, relative)));
        }

        return root;
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("content: the committed manifest generates the shared bag types", () =>
        {
            string root = MakeTree();
            try
            {
                int status = GenContent.Run(root, Array.Empty<string>());
                Check.Equal(0, status);
                string cs = Temp.Read(Path.Combine(root, "ck2net", "Api", "Content", "ContentDefinitions.g.cs"));
                Check.Match(cs, "public abstract class ContentDefinition");
                Check.Match(cs, "public readonly struct ContentValue");
                Check.Match(cs, @"protected IList<T> ListOf<T>\(string field\)");
                Check.Match(cs, @"private sealed class ContentList<T> : IList<T>, IContentList");
                Check.Match(cs, "public enum HoldingCategory");
                Check.DoesNotMatch(cs, @"public sealed class \w+Definition : ContentDefinition",
                    "no kind class is emitted: the Base is the type");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("content: a kind with no Base row is refused, and nothing is written", () =>
        {
            string root = MakeTree();
            try
            {
                string kinds = Path.Combine(root, "ck2net", "gen", "kinds.csv");
                string text = Temp.Read(kinds);
                Check.Match(text, ",base\n", "the fixture relies on the pilot row's base column");
                string[] lines = text.Split('\n');
                int at = Array.FindIndex(lines, line => line.StartsWith("building,", StringComparison.Ordinal));
                Check.True(at >= 0, "the fixture relies on the pilot kind row");
                lines[at] = lines[at].Substring(0, lines[at].LastIndexOf(',')) + ",bogus_base";
                Temp.Write(kinds, string.Join('\n', lines));
                try
                {
                    GenContent.Run(root, Array.Empty<string>());
                    throw new Exception("expected the generator to refuse the unknown base");
                }
                catch (ToolException ex)
                {
                    Check.Match(ex.Message, @"kind 'building': base 'bogus_base' has no row in ck2net/gen/base/bases\.csv");
                    Check.Match(ex.Message, "so the kind has no Base to be its type");
                }
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("content: the kind family is a label, not the base link", () =>
        {
            string root = MakeTree();
            try
            {
                string kinds = Path.Combine(root, "ck2net", "gen", "kinds.csv");
                string text = Temp.Read(kinds);
                Check.Match(text, "building,buildings,", "the fixture relies on the pilot row's family");
                Temp.Write(kinds, text.Replace("building,buildings,", "building,bogus_family,", StringComparison.Ordinal));
                Check.Equal(0, GenContent.Run(root, Array.Empty<string>()));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("content: a requires token matching more than one kind or family is refused", () =>
        {
            string root = MakeTree();
            try
            {
                string kinds = Path.Combine(root, "ck2net", "gen", "kinds.csv");
                string text = Temp.Read(kinds);
                Check.Match(text, "law,laws,", "the fixture relies on the law row's family");
                Check.Match(text, "job_title,job_titles,", "the fixture relies on the job_title requires row");
                Temp.Write(kinds, text.Replace("law,laws,", "law,job_actions,", StringComparison.Ordinal));
                try
                {
                    GenContent.Run(root, Array.Empty<string>());
                    throw new Exception("expected the generator to refuse the ambiguous requires target");
                }
                catch (ToolException ex)
                {
                    Check.Match(ex.Message, @"kind 'job_title': requires 'job_actions' is ambiguous, matching kinds job_action, law");
                    Check.Match(ex.Message, "a requires target must name one kind or one unique family");
                }

                Temp.Write(kinds, text.Replace("law,laws,", "law,job_titles,", StringComparison.Ordinal));
                Check.Equal(0, GenContent.Run(root, Array.Empty<string>()));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}
