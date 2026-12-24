using System;
using System.IO;
using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;

namespace Ck2se.Build;

// The per-mod, per-machine build settings. Written at scaffold time by
// 'ck2se new-mod' (or later by the mod project's own 'mod.cmd configure') and
// read at build/deploy time by the project's MSBuild and mod.cmd:
// %LOCALAPPDATA%\CK2SE\<modid>.build.json, or CK2SE_BUILD_CONFIG when set.
public sealed class ModBuildConfig
{
    public string ModId { get; set; } = "";
    public string Ck2seDir { get; set; } = "";
    public string ApiDir { get; set; } = "";
    public string ModsRoot { get; set; } = "";
    public string Dotnet { get; set; } = "";
}

public static class ModBuildConfigRules
{
    public const string EnvironmentVariable = "CK2SE_BUILD_CONFIG";
    public const string FolderName = "CK2SE";
    public const int Version = 1;

    public static string FileName(string modId)
    {
        return modId + ".build.json";
    }

    public static string DefaultPath(string modId, string localApplicationData)
    {
        if (string.IsNullOrEmpty(localApplicationData))
        {
            throw new BuildException(
                $"cannot resolve the local application data folder (%LOCALAPPDATA%) for the build config; set {EnvironmentVariable} to a file path.");
        }

        return Path.Combine(localApplicationData, FolderName, FileName(modId));
    }

    public static string DefaultPath(string modId)
    {
        return DefaultPath(modId, Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData));
    }

    public static string ResolvePath(string modId, string? environmentValue = null)
    {
        string? fromEnvironment = environmentValue ?? Environment.GetEnvironmentVariable(EnvironmentVariable);
        if (!string.IsNullOrWhiteSpace(fromEnvironment))
        {
            return ConfigPaths.ResolveAgainstCurrentDirectory(fromEnvironment);
        }

        return DefaultPath(modId);
    }

    public static string Serialize(ModBuildConfig config)
    {
        using var stream = new MemoryStream();
        using (var writer = new Utf8JsonWriter(stream, new JsonWriterOptions
               {
                   Indented = true,
                   NewLine = "\n",
                   Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping,
               }))
        {
            writer.WriteStartObject();
            writer.WriteNumber("version", Version);
            WriteIfSet(writer, "modId", config.ModId);
            WriteIfSet(writer, "ck2seDir", config.Ck2seDir);
            WriteIfSet(writer, "apiDir", config.ApiDir);
            WriteIfSet(writer, "modsRoot", config.ModsRoot);
            WriteIfSet(writer, "dotnet", config.Dotnet);
            writer.WriteEndObject();
        }

        return Encoding.UTF8.GetString(stream.ToArray()) + "\n";
    }

    public static ModBuildConfig Parse(string json, string source)
    {
        var config = new ModBuildConfig();
        try
        {
            using JsonDocument document = JsonDocument.Parse(
                json,
                new JsonDocumentOptions { AllowTrailingCommas = true, CommentHandling = JsonCommentHandling.Skip });
            if (document.RootElement.ValueKind != JsonValueKind.Object)
            {
                throw new BuildException($"mod build config '{source}' must hold a JSON object; fix the file or run mod.cmd configure.");
            }

            foreach (JsonProperty property in document.RootElement.EnumerateObject())
            {
                string target = property.Name switch
                {
                    "modId" => "modId",
                    "ck2seDir" => "ck2seDir",
                    "apiDir" => "apiDir",
                    "modsRoot" => "modsRoot",
                    "dotnet" => "dotnet",
                    _ => "",
                };
                if (target.Length == 0)
                {
                    continue;
                }

                if (property.Value.ValueKind == JsonValueKind.Null)
                {
                    config.Set(target, "");
                }
                else if (property.Value.ValueKind == JsonValueKind.String)
                {
                    config.Set(target, property.Value.GetString() ?? "");
                }
                else
                {
                    throw new BuildException(
                        $"mod build config '{source}': key '{property.Name}' must be a string path; fix the file or run mod.cmd configure.");
                }
            }
        }
        catch (JsonException ex)
        {
            throw new BuildException(
                $"mod build config '{source}' is not valid JSON: {ex.Message}. Fix the file or run 'mod.cmd configure'.");
        }

        return config;
    }

    public static ModBuildConfig Load(string path)
    {
        if (!File.Exists(path))
        {
            return new ModBuildConfig();
        }

        string text;
        try
        {
            text = File.ReadAllText(path, Encoding.UTF8);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException($"cannot read mod build config '{path}': {ex.Message}.");
        }

        return Parse(text, path);
    }

    public static void Save(string path, ModBuildConfig config)
    {
        string json = Serialize(config);
        string? directory = Path.GetDirectoryName(path);
        try
        {
            if (!string.IsNullOrEmpty(directory))
            {
                Directory.CreateDirectory(directory);
            }

            string temp = path + ".tmp";
            File.WriteAllText(temp, json, new UTF8Encoding(false));
            File.Move(temp, path, overwrite: true);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException($"cannot write mod build config '{path}': {ex.Message}.");
        }
    }

    private static void WriteIfSet(Utf8JsonWriter writer, string name, string value)
    {
        if (value.Length > 0)
        {
            writer.WriteString(name, value);
        }
    }

    private static void Set(this ModBuildConfig config, string key, string value)
    {
        switch (key)
        {
            case "modId":
                config.ModId = value;
                break;
            case "ck2seDir":
                config.Ck2seDir = value;
                break;
            case "apiDir":
                config.ApiDir = value;
                break;
            case "modsRoot":
                config.ModsRoot = value;
                break;
            case "dotnet":
                config.Dotnet = value;
                break;
        }
    }
}
