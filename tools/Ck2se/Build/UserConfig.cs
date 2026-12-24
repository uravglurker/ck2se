using System;
using System.Collections.Generic;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Ck2se.Build;

public static class GameBuild
{
    public const long ExpectedSize = 24236024;
    public const string ExpectedSha256 = "a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";
    public const string Expectation =
        "CK2 3.3.3: CK2game.exe 24,236,024 bytes, SHA-256 a0cc8e92287ac900b0552f5cca20df5acedf4773244923a77b15bcdbe143b13d";
    public const string SteamHint =
        "%ProgramFiles(x86)%\\Steam\\steamapps\\common\\Crusader Kings II\\CK2game.exe";

    public static string MissingGameExe(string path, string label)
    {
        return $"game executable not found at '{path}' ({label}; resolved from --game, CK2_GAME_EXE or the saved " +
               "game.exe). Pass '--game <path to CK2game.exe>', unset CK2_GAME_EXE, or clear the saved path with " +
               $"'ck2se configure --set game.exe='. Supported build: {Expectation}.";
    }

    public static string NoGameExe()
    {
        return "no CK2game.exe selected for --game: pass 'ck2se test --game <path to CK2game.exe>', set " +
               "CK2_GAME_EXE, or save the path with 'ck2se configure --set game.exe=<path>'. " +
               $"Supported build: {Expectation}.";
    }
}

// The persisted user configuration: one machine/user-scoped JSON file holding
// the paths that are the same on every invocation. It plugs into the resolver
// as the config layer (flag > environment > config > discovery).
public sealed class UserConfig : IConfigLayer
{
    public static readonly string[] KeyNames = { "game.exe", "mods.root", "install.dir", "dotnet", "cmake", "vs.root" };

    public string GameExe { get; set; } = "";
    public string InstallDir { get; set; } = "";
    public string ModsRoot { get; set; } = "";
    public string Dotnet { get; set; } = "";
    public string CMake { get; set; } = "";
    public string VsRoot { get; set; } = "";

    public bool IsEmpty =>
        GameExe.Length == 0 && InstallDir.Length == 0 && ModsRoot.Length == 0 &&
        Dotnet.Length == 0 && CMake.Length == 0 && VsRoot.Length == 0;

    public static string? CanonicalKey(string raw)
    {
        string compact = raw.Trim().ToLowerInvariant()
            .Replace(".", "").Replace("-", "").Replace("_", "");
        return compact switch
        {
            "game" or "gameexe" => "game.exe",
            "modsroot" => "mods.root",
            "installdir" => "install.dir",
            "dotnet" or "dotnetexe" => "dotnet",
            "cmake" or "cmakeexe" => "cmake",
            "vsroot" => "vs.root",
            _ => null,
        };
    }

    public string GetValue(string key)
    {
        return key switch
        {
            "game.exe" => GameExe,
            "install.dir" => InstallDir,
            "mods.root" => ModsRoot,
            "dotnet" => Dotnet,
            "cmake" => CMake,
            "vs.root" => VsRoot,
            _ => "",
        };
    }

    public void SetValue(string key, string value)
    {
        switch (key)
        {
            case "game.exe":
                GameExe = value;
                break;
            case "install.dir":
                InstallDir = value;
                break;
            case "mods.root":
                ModsRoot = value;
                break;
            case "dotnet":
                Dotnet = value;
                break;
            case "cmake":
                CMake = value;
                break;
            case "vs.root":
                VsRoot = value;
                break;
        }
    }

    public string? Get(string key)
    {
        string? canonical = CanonicalKey(key);
        if (canonical is null)
        {
            return null;
        }

        string value = GetValue(canonical);
        return value.Length == 0 ? null : value;
    }
}

public static class ConfigPaths
{
    public static string Expand(string raw)
    {
        string value = raw.Trim().Trim('"');
        value = Environment.ExpandEnvironmentVariables(value);
        if (value == "~" ||
            value.StartsWith("~\\", StringComparison.Ordinal) ||
            value.StartsWith("~/", StringComparison.Ordinal))
        {
            string profile = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
            value = Path.Combine(profile, value.Substring(value.Length > 1 ? 2 : 1));
        }

        return value;
    }

    public static string FullPath(string raw, string label)
    {
        string expanded = Expand(raw);
        if (expanded.Length == 0 || !Path.IsPathFullyQualified(expanded))
        {
            throw new BuildException(
                $"{label} must be an absolute path (got '{raw}'); use a full path such as C:\\... or a leading ~ for your home folder.");
        }

        return Path.GetFullPath(expanded);
    }

    public static string ResolveAgainstCurrentDirectory(string raw)
    {
        return Path.GetFullPath(Expand(raw));
    }
}

public static class ConfigStore
{
    public const string EnvironmentVariable = "CK2SE_CONFIG";

    public static string DefaultPath()
    {
        string local = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
        if (string.IsNullOrEmpty(local))
        {
            throw new BuildException(
                $"cannot resolve the local application data folder (%LOCALAPPDATA%) for the user config; pass --config <path> or set {EnvironmentVariable}.");
        }

        return Path.Combine(local, "CK2SE", "config.json");
    }

    public static string ResolvePath(string? flagPath)
    {
        if (!string.IsNullOrWhiteSpace(flagPath))
        {
            return ConfigPaths.ResolveAgainstCurrentDirectory(flagPath);
        }

        string? fromEnvironment = Environment.GetEnvironmentVariable(EnvironmentVariable);
        if (!string.IsNullOrWhiteSpace(fromEnvironment))
        {
            return ConfigPaths.ResolveAgainstCurrentDirectory(fromEnvironment);
        }

        return DefaultPath();
    }

    public static string DescribeSource(string? flagPath)
    {
        if (!string.IsNullOrWhiteSpace(flagPath))
        {
            return "--config";
        }

        return string.IsNullOrWhiteSpace(Environment.GetEnvironmentVariable(EnvironmentVariable))
            ? "default"
            : EnvironmentVariable;
    }

    public static UserConfig Load(string path)
    {
        var config = new UserConfig();
        if (!File.Exists(path))
        {
            return config;
        }

        string text;
        try
        {
            text = File.ReadAllText(path, Encoding.UTF8);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException(
                $"cannot read config file '{path}': {ex.Message}. Fix the file or run 'ck2se configure --reset'.");
        }

        try
        {
            using JsonDocument document = JsonDocument.Parse(
                text,
                new JsonDocumentOptions { AllowTrailingCommas = true, CommentHandling = JsonCommentHandling.Skip });
            if (document.RootElement.ValueKind != JsonValueKind.Object)
            {
                throw new BuildException(
                    $"config file '{path}' must hold a JSON object of saved paths; fix the file or run 'ck2se configure --reset'.");
            }

            foreach (JsonProperty property in document.RootElement.EnumerateObject())
            {
                string? canonical = UserConfig.CanonicalKey(property.Name);
                if (canonical is null)
                {
                    continue;
                }

                if (property.Value.ValueKind == JsonValueKind.Null)
                {
                    config.SetValue(canonical, "");
                }
                else if (property.Value.ValueKind == JsonValueKind.String)
                {
                    config.SetValue(canonical, property.Value.GetString() ?? "");
                }
                else
                {
                    throw new BuildException(
                        $"config file '{path}': key '{property.Name}' must be a string path; fix the file or run 'ck2se configure --reset'.");
                }
            }
        }
        catch (JsonException ex)
        {
            throw new BuildException(
                $"config file '{path}' is not valid JSON: {ex.Message}. Fix the file or run 'ck2se configure --reset'.");
        }

        return config;
    }

    public static void Save(string path, UserConfig config)
    {
        if (config.IsEmpty)
        {
            Delete(path);
            return;
        }

        string? directory = Path.GetDirectoryName(path);
        try
        {
            if (!string.IsNullOrEmpty(directory))
            {
                Directory.CreateDirectory(directory);
            }

            string temp = path + ".tmp";
            File.WriteAllText(temp, Serialize(config), new UTF8Encoding(false));
            File.Move(temp, path, overwrite: true);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException($"cannot write config file '{path}': {ex.Message}.");
        }
    }

    public static string Serialize(UserConfig config)
    {
        using var stream = new MemoryStream();
        using (var writer = new Utf8JsonWriter(stream, new JsonWriterOptions { Indented = true, NewLine = "\n" }))
        {
            writer.WriteStartObject();
            writer.WriteNumber("version", 1);
            WriteIfSet(writer, "gameExe", config.GameExe);
            WriteIfSet(writer, "installDir", config.InstallDir);
            WriteIfSet(writer, "modsRoot", config.ModsRoot);
            WriteIfSet(writer, "dotnet", config.Dotnet);
            WriteIfSet(writer, "cmake", config.CMake);
            WriteIfSet(writer, "vsRoot", config.VsRoot);
            writer.WriteEndObject();
        }

        return Encoding.UTF8.GetString(stream.ToArray()) + "\n";
    }

    private static void WriteIfSet(Utf8JsonWriter writer, string name, string value)
    {
        if (value.Length > 0)
        {
            writer.WriteString(name, value);
        }
    }

    public static bool Delete(string path)
    {
        if (!File.Exists(path))
        {
            return false;
        }

        try
        {
            File.Delete(path);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException($"cannot delete config file '{path}': {ex.Message}.");
        }

        return true;
    }
}

public sealed record ConfigValidationResult(string Value, string? Message);

public static class ConfigValidation
{
    public static ConfigValidationResult Validate(string key, string raw, UserConfig context)
    {
        string trimmed = raw.Trim();
        if (trimmed.Length == 0)
        {
            return new ConfigValidationResult("", null);
        }

        switch (key)
        {
            case "game.exe":
                return ValidateGameExe(trimmed);
            case "mods.root":
            case "install.dir":
                return ValidateDeployFolder(key, trimmed, context);
            case "dotnet":
                return ValidateTool(key, trimmed, "dotnet.exe", "a .NET 10 SDK install");
            case "cmake":
                return ValidateTool(key, trimmed, "cmake.exe", "CMake 3.21 or newer");
            case "vs.root":
                return ValidateVsRoot(trimmed);
            default:
                throw new BuildException($"unknown config key '{key}'; keys: {string.Join(", ", UserConfig.KeyNames)}.");
        }
    }

    private static ConfigValidationResult ValidateGameExe(string raw)
    {
        string path = ConfigPaths.FullPath(raw, "game.exe");
        string leaf = Path.GetFileName(path);
        if (!string.Equals(leaf, "CK2game.exe", StringComparison.OrdinalIgnoreCase))
        {
            throw new BuildException(
                $"game.exe must name the game executable CK2game.exe (got '{leaf}'). " +
                $"CK2SE supports only {GameBuild.Expectation}.");
        }

        if (Directory.Exists(path))
        {
            throw new BuildException(
                $"game.exe must be the CK2game.exe file, not a folder ('{path}'). Supported build: {GameBuild.Expectation}.");
        }

        if (!File.Exists(path))
        {
            throw new BuildException(
                $"game.exe not found at '{path}'. Pass the path to the Crusader Kings II executable; supported build: " +
                $"{GameBuild.Expectation}. The default Steam location is {GameBuild.SteamHint}. Builds and Tier A tests " +
                "do not need the game: leave game.exe unset if CK2 is not installed.");
        }

        long size = new FileInfo(path).Length;
        string hash = HashFile(path);
        if (size == GameBuild.ExpectedSize && string.Equals(hash, GameBuild.ExpectedSha256, StringComparison.OrdinalIgnoreCase))
        {
            return new ConfigValidationResult(path, $"game.exe verified: {GameBuild.Expectation}");
        }

        return new ConfigValidationResult(
            path,
            $"warning: '{path}' is {size} bytes with SHA-256 {hash}; CK2SE supports only {GameBuild.Expectation}. " +
            "The path was saved, but the launcher and Tier B will refuse this executable.");
    }

    private static ConfigValidationResult ValidateDeployFolder(string key, string raw, UserConfig context)
    {
        string path = ConfigPaths.FullPath(raw, key);
        string label = key == "mods.root" ? "--mods-root" : "--install-dir";
        string? gameExeDir = null;
        if (!string.IsNullOrEmpty(context.GameExe))
        {
            try
            {
                string gamePath = ConfigPaths.FullPath(context.GameExe, "game.exe");
                gameExeDir = Path.GetDirectoryName(gamePath);
            }
            catch (BuildException)
            {
                gameExeDir = null;
            }
        }

        string safe;
        try
        {
            safe = DeployGuard.AssertSafeDeployTarget(path, label, gameExeDir);
        }
        catch (BuildException ex)
        {
            throw new BuildException($"invalid {key}: {ex.Message}");
        }

        string otherKey = key == "mods.root" ? "install.dir" : "mods.root";
        string otherValue = context.GetValue(otherKey);
        if (!string.IsNullOrEmpty(otherValue))
        {
            string otherPath = "";
            try
            {
                otherPath = ConfigPaths.FullPath(otherValue, otherKey);
            }
            catch (BuildException)
            {
            }

            if (otherPath.Length > 0 &&
                (DeployGuard.IsPathInside(safe, otherPath) || DeployGuard.IsPathInside(otherPath, safe)))
            {
                throw new BuildException(
                    $"invalid {key}: '{safe}' overlaps the saved {otherKey} '{otherPath}'; pass two separate folders " +
                    "for the runtime and the CK2 mod folder.");
            }
        }

        return new ConfigValidationResult(safe, null);
    }

    private static ConfigValidationResult ValidateTool(string key, string raw, string expectedLeaf, string requirement)
    {
        string path = ConfigPaths.FullPath(raw, key);
        if (Directory.Exists(path) || !File.Exists(path))
        {
            throw new BuildException(
                $"{key} executable not found at '{path}'. Pass {expectedLeaf} from {requirement}, or clear it with 'ck2se configure --set {key}='.");
        }

        return new ConfigValidationResult(path, null);
    }

    private static ConfigValidationResult ValidateVsRoot(string raw)
    {
        string path = ConfigPaths.FullPath(raw, "vs.root");
        if (!Directory.Exists(path))
        {
            throw new BuildException(
                $"Visual Studio install folder not found at '{path}'. Pass the Visual Studio 2022 installation directory, or clear it with 'ck2se configure --set vs.root='.");
        }

        if (!Directory.Exists(Path.Combine(path, "VC", "Tools", "MSVC")))
        {
            throw new BuildException(
                $"Visual Studio install at '{path}' has no MSVC C++ toolset (VC\\Tools\\MSVC). Pass the Visual Studio 2022 " +
                "installation directory with the 'Desktop development with C++' workload.");
        }

        return new ConfigValidationResult(path, null);
    }

    public static string HashFile(string path)
    {
        try
        {
            using FileStream stream = File.OpenRead(path);
            return Convert.ToHexString(SHA256.HashData(stream)).ToLowerInvariant();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            throw new BuildException($"cannot read '{path}': {ex.Message}");
        }
    }
}

public static class ConfigDiscovery
{
    public static string DiscoverGameExe()
    {
        foreach (string? root in new[]
                 {
                     Environment.GetEnvironmentVariable("ProgramFiles(x86)"),
                     Environment.GetEnvironmentVariable("ProgramFiles"),
                 })
        {
            if (string.IsNullOrEmpty(root))
            {
                continue;
            }

            string candidate = Path.Combine(root, "Steam", "steamapps", "common", "Crusader Kings II", "CK2game.exe");
            if (File.Exists(candidate))
            {
                return candidate;
            }
        }

        return "";
    }

    public static string DefaultModsRoot()
    {
        return Path.Combine(DeployGuard.GetDocumentsDirectory(), "Paradox Interactive", "Crusader Kings II", "mod");
    }

    public static string DefaultInstallDir()
    {
        return Path.Combine(DeployGuard.GetDocumentsDirectory(), "Paradox Interactive", "Crusader Kings II", "ck2se");
    }

    public static readonly string[] EnvironmentVariables =
    {
        "CK2_GAME_EXE", "CK2SE_INSTALL_DIR", "CK2SE_MODS_ROOT", "CK2SE_DOTNET", "CK2SE_CMAKE", "CK2SE_VS_ROOT", "CK2SE_PRESET",
    };
}
