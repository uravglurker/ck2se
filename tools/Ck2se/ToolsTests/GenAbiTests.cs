using System;
using System.IO;
using Ck2se.Tools;

namespace Ck2se.ToolsTests;

internal static class GenAbiTests
{
    private const string CsvHead =
        "index,word,name,native_typedef,native_signature,managed_signature,return,version,contract,docs\n";

    private const string Markers =
        "# Fixture ABI\n\n<!-- gen-abi:entries:start -->\nold\n<!-- gen-abi:entries:end -->\n";

    private static string MakeTree(string routeKey, string plainKey = "The scope handle")
    {
        string root = Temp.Dir("ck2abi-");
        string csv = CsvHead +
            "1,1,Version,,int,int,\"int, the ABI version\",1,Version contract.,\n" +
            "2,2,LaunchWord,StatusFn,unsigned char(__cdecl*)(void),\"delegate* unmanaged[Cdecl]<byte>\"," +
            "byte status,1,Launches the game.," + routeKey + "\n" +
            "3,3,ScopeRead,IntFn,int(__cdecl*)(void* character),\"delegate* unmanaged[Cdecl]<nint, int>\"," +
            "int value,1,Reads a value.," + plainKey + "\n";
        Temp.Write(Path.Combine(root, "ck2net", "gen", "abi.csv"), csv);
        Temp.Write(Path.Combine(root, "docs", "ABI.md"), Markers);
        Temp.Write(Path.Combine(root, "ck2net", "Plugin", "ck2net.cpp"),
            "table->LaunchWord = &Fn;\ntable->ScopeRead = &Fn2;\n");
        Temp.Write(Path.Combine(root, "docs", "ck2net.md"), "# CK2NET\n\n## The scope handle\n");
        Temp.Write(Path.Combine(root, "docs", "ck2net-http.md"), "# HTTP\n\n## POST /game/launch\n");
        return root;
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("abi: route docs keys cite docs/ck2net-http.md and plain keys cite docs/ck2net.md", () =>
        {
            string root = MakeTree("POST /game/launch");
            try
            {
                Check.Equal(0, GenAbi.Run(root, Array.Empty<string>()));
                string doc = Temp.Read(Path.Combine(root, "docs", "ABI.md"));
                Check.Match(doc,
                    "`LaunchWord`\\(void\\) -> byte status\\. Launches the game\\. " +
                    "See docs/ck2net-http\\.md \"POST /game/launch\"\\. \\(word 2, v1\\)");
                Check.Match(doc,
                    "`ScopeRead`\\(void\\* character\\) -> int value\\. Reads a value\\. " +
                    "See docs/ck2net\\.md \"The scope handle\"\\. \\(word 3, v1\\)");
                Check.Equal(0, GenAbi.Run(root, new[] { "--check" }));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("abi: a route docs key only resolves against a docs/ck2net-http.md heading", () =>
        {
            string root = MakeTree("POST /game/missing");
            try
            {
                string pipeline = Path.Combine(root, "docs", "ck2net.md");
                Temp.Write(pipeline, Temp.Read(pipeline) + "\n## POST /game/missing\n");
                Check.ThrowsMatch(
                    () => GenAbi.Run(root, Array.Empty<string>()),
                    "docs key \"POST /game/missing\" has no heading in docs/ck2net-http\\.md");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("abi: a plain docs key only resolves against a docs/ck2net.md heading", () =>
        {
            string root = MakeTree("POST /game/launch", "Missing section");
            try
            {
                string http = Path.Combine(root, "docs", "ck2net-http.md");
                Temp.Write(http, Temp.Read(http) + "\n## Missing section\n");
                Check.ThrowsMatch(
                    () => GenAbi.Run(root, Array.Empty<string>()),
                    "docs key \"Missing section\" has no heading in docs/ck2net\\.md");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}
