using System;
using System.IO;
using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;

namespace Ck2se.Build;

// The per-plugin, per-machine build settings for a native C++ plugin project
// scaffolded by 'ck2se new-plugin' or rewritten by the project's
// 'plugin.cmd configure': %LOCALAPPDATA%\CK2SE\<pluginid>.build.json, or
// CK2SE_BUILD_CONFIG when set.
public sealed class PluginBuildConfig
{
    public string PluginId { get; set; } = "";
    public string Ck2seDir { get; set; } = "";
    public string IncludeDir { get; set; } = "";
    public string ModsRoot { get; set; } = "";
    public string VsRoot { get; set; } = "";
}

public static class PluginBuildConfigRules
{
    public static string FileName(string pluginId)
    {
        return ModBuildConfigRules.FileName(pluginId);
    }

    public static string DefaultPath(string pluginId, string localApplicationData)
    {
        return ModBuildConfigRules.DefaultPath(pluginId, localApplicationData);
    }

    public static string DefaultPath(string pluginId)
    {
        return ModBuildConfigRules.DefaultPath(pluginId);
    }

    public static string ResolvePath(string pluginId, string? environmentValue = null)
    {
        return ModBuildConfigRules.ResolvePath(pluginId, environmentValue);
    }

    public static string Serialize(PluginBuildConfig config)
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
            writer.WriteNumber("version", ModBuildConfigRules.Version);
            WriteIfSet(writer, "pluginId", config.PluginId);
            WriteIfSet(writer, "ck2seDir", config.Ck2seDir);
            WriteIfSet(writer, "includeDir", config.IncludeDir);
            WriteIfSet(writer, "modsRoot", config.ModsRoot);
            WriteIfSet(writer, "vsRoot", config.VsRoot);
            writer.WriteEndObject();
        }

        return Encoding.UTF8.GetString(stream.ToArray()) + "\n";
    }

    public static PluginBuildConfig Parse(string json, string source)
    {
        var config = new PluginBuildConfig();
        try
        {
            using JsonDocument document = JsonDocument.Parse(
                json,
                new JsonDocumentOptions { AllowTrailingCommas = true, CommentHandling = JsonCommentHandling.Skip });
            if (document.RootElement.ValueKind != JsonValueKind.Object)
            {
                throw new BuildException($"plugin build config '{source}' must hold a JSON object; fix the file or run plugin.cmd configure.");
            }

            foreach (JsonProperty property in document.RootElement.EnumerateObject())
            {
                string target = property.Name switch
                {
                    "pluginId" => "pluginId",
                    "ck2seDir" => "ck2seDir",
                    "includeDir" => "includeDir",
                    "modsRoot" => "modsRoot",
                    "vsRoot" => "vsRoot",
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
                        $"plugin build config '{source}': key '{property.Name}' must be a string path; fix the file or run plugin.cmd configure.");
                }
            }
        }
        catch (JsonException ex)
        {
            throw new BuildException(
                $"plugin build config '{source}' is not valid JSON: {ex.Message}. Fix the file or run 'plugin.cmd configure'.");
        }

        return config;
    }

    public static PluginBuildConfig Load(string path)
    {
        if (!File.Exists(path))
        {
            return new PluginBuildConfig();
        }

        string text;
        try
        {
            text = File.ReadAllText(path, Encoding.UTF8);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException($"cannot read plugin build config '{path}': {ex.Message}.");
        }

        return Parse(text, path);
    }

    public static void Save(string path, PluginBuildConfig config)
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
            throw new BuildException($"cannot write plugin build config '{path}': {ex.Message}.");
        }
    }

    private static void WriteIfSet(Utf8JsonWriter writer, string name, string value)
    {
        if (value.Length > 0)
        {
            writer.WriteString(name, value);
        }
    }

    private static void Set(this PluginBuildConfig config, string key, string value)
    {
        switch (key)
        {
            case "pluginId":
                config.PluginId = value;
                break;
            case "ck2seDir":
                config.Ck2seDir = value;
                break;
            case "includeDir":
                config.IncludeDir = value;
                break;
            case "modsRoot":
                config.ModsRoot = value;
                break;
            case "vsRoot":
                config.VsRoot = value;
                break;
        }
    }
}
