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

        runner.Add("content: a kind family with no Base row is refused, and nothing is written", () =>
        {
            string root = MakeTree();
            try
            {
                string kinds = Path.Combine(root, "ck2net", "gen", "kinds.csv");
                string text = Temp.Read(kinds);
                Check.Match(text, "building,buildings,", "the fixture relies on the pilot row's family");
                Temp.Write(kinds, text.Replace("building,buildings,", "building,bogus_family,", StringComparison.Ordinal));
                try
                {
                    GenContent.Run(root, Array.Empty<string>());
                    throw new Exception("expected the generator to refuse the unknown family");
                }
                catch (ToolException ex)
                {
                    Check.Match(ex.Message, @"family 'bogus_family' has no row in ck2net/gen/base/bases\.csv");
                    Check.Match(ex.Message, "so the kind has no Base to be its type");
                }
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}
