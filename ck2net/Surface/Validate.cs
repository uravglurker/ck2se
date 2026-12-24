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

/// <summary>The census validation report: what the committed dump pins about CK2NET, and what it cannot pin, printed from the rows themselves.</summary>
internal static partial class Validate
{
    private const string FixtureName = "save-5a17f1c7e000";
    private const string MembersPath = "ck2net/gen/base/members.csv";

    private const BindingFlags PublicDeclared =
        BindingFlags.Public | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;

    /// <summary>The five census kinds this table validates.</summary>
    private static readonly string[] CensusKinds = { "character", "title", "province", "religion", "culture" };

    private static readonly string[] SrcKinds = { "object-read", "engine-dispatch" };

    private static readonly CultureInfo Invariant = CultureInfo.InvariantCulture;

    private static int _failures;

    private static string VerdictName(Verdict verdict) => verdict switch
    {
        Verdict.Answered => "answered",
        Verdict.Assumption => "assumption",
        Verdict.Contract => "contract",
        Verdict.Gap => "gap",
        Verdict.NotCarried => "not-carried",
        _ => "provenance",
    };

    private static string Text(JsonObject json, string path)
    {
        JsonNode? node = json;
        foreach (string part in path.Split('.'))
            node = (node as JsonObject)?[part];
        return node is JsonValue value && value.TryGetValue(out string? text) ? text : "missing";
    }

    private static string N(long value) => value.ToString("N0", Invariant);

    private static string Short(string hash) => hash.Length <= 12 ? hash : hash[..12] + "...";

    /// <summary>The fixture is named relative to the checkout, so two runs print the same line.</summary>
    private static string Show(string directory)
    {
        string root = RepoRoot();
        string full = Path.GetFullPath(directory);
        return full.StartsWith(root + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase)
            ? full[(root.Length + 1)..].Replace(Path.DirectorySeparatorChar, '/')
            : full;
    }

    private static string RepoRoot()
    {
        var directory = new DirectoryInfo(AppContext.BaseDirectory);
        while (directory is not null)
        {
            if (File.Exists(Path.Combine(directory.FullName, "ck2net", "gen", "base", "members.csv")))
                return directory.FullName;
            directory = directory.Parent;
        }

        return AppContext.BaseDirectory;
    }
}
