using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace Ck2Net.Surface;

/// <summary>A census corpus as an offline reader sees it: header.json parsed, COMPLETE read, and every file the header names read and hashed.</summary>
internal sealed class Corpus
{
    internal string Directory = string.Empty;
    internal JsonObject Header = new JsonObject();
    internal long TotalRows;
    internal string HeaderSha256 = string.Empty;
    internal string Complete = string.Empty;
    internal readonly List<CorpusFile> Files = new List<CorpusFile>();
    internal readonly Dictionary<string, CorpusCheck> Checks = new Dictionary<string, CorpusCheck>(StringComparer.Ordinal);
}

/// <summary>One of the dump's own agreement checks: how many values it compared and how many agreed.</summary>
internal sealed class CorpusCheck
{
    internal string Key = string.Empty;
    internal long Compared;
    internal long Agree;
}

/// <summary>One census file: what the header claims about it, and what is on disk.</summary>
internal sealed class CorpusFile
{
    internal string Name = string.Empty;
    internal string Kind = string.Empty;
    internal bool Present;
    internal long HeaderRows;
    internal string HeaderSha256 = string.Empty;
    internal string ActualSha256 = string.Empty;
    internal readonly List<CorpusRow> Rows = new List<CorpusRow>();
}

/// <summary>One census row.</summary>
internal sealed class CorpusRow
{
    internal string Kind = string.Empty;
    internal string File = string.Empty;
    internal int Line;
    internal bool HasId;
    internal long? Id;
    internal long Ord;
    internal bool HasName;
    internal string? Name;
    internal bool HasNameState;
    internal string? NameState;
    internal string? Loc;
    internal string? Src;

    internal static CorpusRow Parse(string kind, string file, int line, string text)
    {
        JsonObject json;
        try
        {
            json = JsonNode.Parse(text) as JsonObject ??
                throw new CorpusException(Where(file, line) + " is not a JSON object");
        }
        catch (JsonException error)
        {
            throw new CorpusException(Where(file, line) + " is not JSON: " + error.Message);
        }

        var row = new CorpusRow { Kind = kind, File = file, Line = line };
        row.HasId = json.ContainsKey("id");
        row.Id = CorpusLoader.Number(json, "id");
        // An answers row has no ord: its locator is loc, the key/probe and the scope.
        row.Ord = kind == "answers"
            ? 0
            : CorpusLoader.Number(json, "ord") ??
                throw new CorpusException(Where(file, line) + " carries no numeric ord");
        row.HasName = json.ContainsKey("name");
        row.Name = CorpusLoader.Text(json, "name");
        row.HasNameState = json.ContainsKey("name_state");
        row.NameState = CorpusLoader.Text(json, "name_state");
        row.Loc = CorpusLoader.Text(json, "loc");
        row.Src = CorpusLoader.Text(json, "src");
        return row;
    }

    internal string At => Where(File, Line);

    private static string Where(string file, int line) => file + "#L" + line;
}

internal sealed class CorpusException : Exception
{
    internal CorpusException(string message)
        : base(message)
    {
    }
}

internal static class CorpusLoader
{
    /// <summary>The one corpus format this reader reads.</summary>
    internal const long ReaderFormat = 1;

    internal static Corpus Read(string directory)
    {
        var corpus = new Corpus { Directory = Path.GetFullPath(directory) };

        string headerPath = Path.Combine(corpus.Directory, "header.json");
        if (!File.Exists(headerPath))
            throw new CorpusException("no header.json in " + corpus.Directory);

        byte[] headerBytes = File.ReadAllBytes(headerPath);
        corpus.HeaderSha256 = Hash(headerBytes);
        corpus.Header = ParseObject(headerBytes, "header.json");

        long? format = Number(corpus.Header, "format");
        if (format != ReaderFormat)
            throw new CorpusException("header.json format is " + (format?.ToString() ?? "missing") +
                ", this reader reads format " + ReaderFormat);

        corpus.TotalRows = Number(corpus.Header, "total_rows") ?? -1;

        string completePath = Path.Combine(corpus.Directory, "COMPLETE");
        if (File.Exists(completePath))
            corpus.Complete = File.ReadAllText(completePath, Encoding.UTF8).Trim();

        if (corpus.Header["files"] is not JsonArray files)
            throw new CorpusException("header.json carries no files array");

        foreach (JsonNode? node in files)
        {
            if (node is not JsonObject entry)
                throw new CorpusException("header.json has a files entry that is not an object");
            var file = new CorpusFile
            {
                Name = Text(entry, "name") ?? throw new CorpusException("header.json has a files entry with no name"),
                HeaderRows = Number(entry, "rows") ?? -1,
                HeaderSha256 = Text(entry, "sha256") ?? string.Empty,
            };
            file.Kind = KindOf(file.Name);
            string path = Path.Combine(corpus.Directory, file.Name);
            file.Present = File.Exists(path);
            if (file.Present)
            {
                byte[] bytes = File.ReadAllBytes(path);
                file.ActualSha256 = Hash(bytes);
                file.Rows.AddRange(ParseRows(file.Kind, file.Name, bytes));
            }
            corpus.Files.Add(file);
        }

        if (File.Exists(Path.Combine(corpus.Directory, AnswersMarkerName)))
            ReadAnswersMarker(corpus);

        ReadChecks(corpus);

        return corpus;
    }

    /// <summary>The check a title dump can make about its own rows: each row's id word.</summary>
    internal const string TitleIdWordsCheck = "title_id_words";

    /// <summary>Reads header.json checks{}: one object per check, each a count of values compared and a count that agreed.</summary>
    private static void ReadChecks(Corpus corpus)
    {
        if (corpus.Header["checks"] is not JsonNode node)
            return;
        if (node is not JsonObject checks)
            throw new CorpusException("header.json checks is not an object");

        foreach (KeyValuePair<string, JsonNode?> entry in checks)
        {
            if (entry.Value is not JsonObject check)
                throw new CorpusException("header.json checks." + entry.Key + " is not an object");
            long compared = Number(check, "compared") ??
                throw new CorpusException("header.json checks." + entry.Key + " carries no numeric compared");
            long agree = Number(check, "agree") ??
                throw new CorpusException("header.json checks." + entry.Key + " carries no numeric agree");
            if (agree < 0 || compared < agree)
                throw new CorpusException("header.json checks." + entry.Key + " compares " + compared +
                    " values and agrees on " + agree);
            corpus.Checks[entry.Key] = new CorpusCheck { Key = entry.Key, Compared = compared, Agree = agree };
        }

        if (!corpus.Checks.TryGetValue(TitleIdWordsCheck, out CorpusCheck? title))
            return;
        CorpusFile? titles = corpus.Files.Find(file => string.Equals(file.Kind, "title", StringComparison.Ordinal));
        if (titles is null)
            return;
        if (title.Agree != titles.HeaderRows)
            throw new CorpusException("header.json checks." + TitleIdWordsCheck + ".agree is " + title.Agree +
                ", " + titles.Name + " is declared with " + titles.HeaderRows + " rows");
    }

    /// <summary>The optional answers file and the marker that ties it to this corpus (design 5).</summary>
    internal const string AnswersFileName = "answers.jsonl";
    internal const string AnswersMarkerName = "answers.COMPLETE";

    /// <summary>Reads answers.COMPLETE: a JSON object naming the corpus header's sha256 and the answers file's own name, row count and sha256.</summary>
    private static void ReadAnswersMarker(Corpus corpus)
    {
        string markerPath = Path.Combine(corpus.Directory, AnswersMarkerName);
        JsonObject marker = ParseObject(File.ReadAllBytes(markerPath), AnswersMarkerName);

        string named = Text(marker, "header_sha256") ?? string.Empty;
        if (!string.Equals(named, corpus.HeaderSha256, StringComparison.Ordinal))
            throw new CorpusException(AnswersMarkerName + " names header " + Short(named) +
                ", header.json hashes to " + Short(corpus.HeaderSha256));

        if (marker["answers"] is not JsonObject answers)
            throw new CorpusException(AnswersMarkerName + " carries no answers block");
        string name = Text(answers, "file") ?? string.Empty;
        if (!string.Equals(name, AnswersFileName, StringComparison.Ordinal))
            throw new CorpusException(AnswersMarkerName + " names " +
                (name.Length == 0 ? "no file" : name) + ", not " + AnswersFileName);
        long rows = Number(answers, "rows") ?? -1;
        string sha256 = Text(answers, "sha256") ?? string.Empty;

        if (corpus.Files.Any(file => string.Equals(file.Name, name, StringComparison.Ordinal)))
            return;

        var file = new CorpusFile
        {
            Name = name,
            Kind = "answers",
            HeaderRows = rows,
            HeaderSha256 = sha256,
        };
        string path = Path.Combine(corpus.Directory, name);
        file.Present = File.Exists(path);
        if (file.Present)
        {
            byte[] bytes = File.ReadAllBytes(path);
            file.ActualSha256 = Hash(bytes);
            file.Rows.AddRange(ParseRows(file.Kind, file.Name, bytes));
        }
        corpus.Files.Add(file);
    }

    private static string Short(string hash) => hash.Length <= 12 ? hash : hash[..12] + "...";

    /// <summary>The kind a census file holds, from its name: census-title.jsonl is a title.</summary>
    internal static string KindOf(string fileName)
    {
        if (string.Equals(fileName, "answers.jsonl", StringComparison.Ordinal))
            return "answers";
        const string prefix = "census-";
        const string suffix = ".jsonl";
        return fileName.StartsWith(prefix, StringComparison.Ordinal) &&
            fileName.EndsWith(suffix, StringComparison.Ordinal) &&
            fileName.Length > prefix.Length + suffix.Length
            ? fileName[prefix.Length..^suffix.Length]
            : fileName;
    }

    internal static string Hash(byte[] bytes) => Convert.ToHexString(SHA256.HashData(bytes)).ToLowerInvariant();

    private static List<CorpusRow> ParseRows(string kind, string file, byte[] bytes)
    {
        string text;
        try
        {
            text = new UTF8Encoding(false, true).GetString(bytes);
        }
        catch (DecoderFallbackException)
        {
            throw new CorpusException(file + " is not UTF-8");
        }

        string[] parts = text.Split('\n');
        int count = parts.Length;
        if (count > 0 && parts[count - 1].Length == 0)
            count--;

        var rows = new List<CorpusRow>(count);
        for (int i = 0; i < count; i++)
        {
            string line = parts[i].TrimEnd('\r');
            if (line.Trim().Length == 0)
                throw new CorpusException(file + "#L" + (i + 1) + " is a blank line");
            rows.Add(CorpusRow.Parse(kind, file, i + 1, line));
        }
        return rows;
    }

    private static JsonObject ParseObject(byte[] bytes, string name)
    {
        string text;
        try
        {
            text = new UTF8Encoding(false, true).GetString(bytes);
        }
        catch (DecoderFallbackException)
        {
            throw new CorpusException(name + " is not UTF-8");
        }

        try
        {
            return JsonNode.Parse(text) as JsonObject ??
                throw new CorpusException(name + " is not a JSON object");
        }
        catch (JsonException error)
        {
            throw new CorpusException(name + " is not JSON: " + error.Message);
        }
    }

    internal static long? Number(JsonObject json, string member)
    {
        if (json[member] is not JsonValue value)
            return null;
        return value.TryGetValue(out long number) ? number : null;
    }

    internal static string? Text(JsonObject json, string member)
    {
        if (json[member] is not JsonValue value)
            return null;
        return value.TryGetValue(out string? text) ? text : null;
    }
}
