using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using Ck2se.Build;

namespace Ck2se.BuildTests;

internal static class PluginRuleTests
{
    public static void Register(TestRunner runner)
    {
        runner.Add("new-plugin: path-derived id, arbitrary name and project identifier", () =>
        {
            Check.Equal("example", PluginRules.DefaultId("Example"));
            Check.Equal("example_plugin", PluginRules.DefaultId("Example_Plugin"));
            Check.Equal("my_plugin", PluginRules.DefaultIdFromPath("C:\\work\\My Plugin"));
            Check.Equal("My Plugin", PluginRules.DefaultNameFromPath("C:\\work\\My Plugin"));
            Check.Equal("MyPlugin", PluginRules.ProjectName("my_plugin"));
            Check.Equal("MyPlugin", PluginRules.ProjectName("My Plugin"));
            PluginRules.ValidateName("Example");
            PluginRules.ValidateName("_A1");
            PluginRules.ValidateName("My Cool Plugin");
            Check.Throws<BuildException>(() => PluginRules.ValidateName(""), "cannot be empty");
            Check.Throws<BuildException>(() => PluginRules.ValidateName("Bad\"Name"), "cannot contain");
            PluginRules.ValidateId("example_1");
            Check.Throws<BuildException>(() => PluginRules.ValidateId("Example"), "lowercase letters");
            Check.Throws<BuildException>(() => PluginRules.ValidateId("1example"), "lowercase letters");
            Check.Throws<BuildException>(() => PluginRules.ValidateId("ex-ample"), "lowercase letters");
        });

        runner.Add("new-plugin: deployed file layout and export assertions", () =>
        {
            string[] deployed = PluginRules.ExpectedDeployedFiles("C:\\mods", "example", "Example");
            Check.Equal(3, deployed.Length);
            Check.Equal("C:\\mods\\example.mod", deployed[0]);
            Check.Equal("C:\\mods\\example\\descriptor.mod", deployed[1]);
            Check.Equal("C:\\mods\\example\\ck2se\\plugins\\Example.dll", deployed[2]);

            string dumpbin =
                "Microsoft (R) COFF/PE Dumper Version 14.42.34433.0\r\n" +
                "Dump of file Example.dll\r\n\r\n" +
                "File Type: DLL\r\n\r\n" +
                "  Section contains the following exports for Example.dll\r\n\r\n" +
                "    00000000 characteristics\r\n" +
                "           0 time date stamp\r\n" +
                "        1D000000 time date stamp\r\n" +
                "     ordinal hint RVA      name\r\n\r\n" +
                "           1    0 00001000 Ck2sePlugin_Load\r\n" +
                "           2    1 00002000 Ck2sePlugin_Version\r\n";
            PluginRules.AssertPluginExports(dumpbin, "Example.dll");
            Check.Throws<BuildException>(
                () => PluginRules.AssertPluginExports(dumpbin.Replace("Ck2sePlugin_Version", "Other", StringComparison.Ordinal), "Example.dll"),
                "does not export Ck2sePlugin_Version");
            Check.Throws<BuildException>(
                () => PluginRules.AssertPluginExports(dumpbin.Replace("Ck2sePlugin_Load", "Other", StringComparison.Ordinal), "Example.dll"),
                "does not export Ck2sePlugin_Load");
        });

        runner.Add("new-plugin: dumpbin lookup uses the highest MSVC toolset", () =>
        {
            string root = Temp.Dir("ck2se-dumpbin-");
            try
            {
                string oldDir = Path.Combine(root, "VC", "Tools", "MSVC", "14.40.1", "bin", "Hostx64", "x64");
                string newDir = Path.Combine(root, "VC", "Tools", "MSVC", "14.42.1", "bin", "Hostx64", "x64");
                Directory.CreateDirectory(oldDir);
                Directory.CreateDirectory(newDir);
                File.WriteAllText(Path.Combine(oldDir, "dumpbin.exe"), "old");
                File.WriteAllText(Path.Combine(newDir, "dumpbin.exe"), "new");
                Check.Equal(Path.Combine(newDir, "dumpbin.exe"), PluginRules.FindDumpbin(root));
                Check.Throws<BuildException>(() => PluginRules.FindDumpbin(Path.Combine(root, "missing")), "dumpbin.exe was not found");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-plugin: template render replaces tokens in names and contents", () =>
        {
            string root = Temp.Dir("ck2se-plugin-template-");
            try
            {
                string template = Path.Combine(root, "template");
                Directory.CreateDirectory(template);
                File.WriteAllText(Path.Combine(template, "Foo.cpp"), "// Foo modid\nconst char* kPluginName = \"ModName\";\n");
                File.WriteAllText(Path.Combine(template, "plugin.ps1"), "$PluginId = 'modid'\n$PluginName = 'Foo'\n");
                File.WriteAllText(Path.Combine(template, "descriptor.mod"), "name = \"ModName\"\n");
                File.WriteAllText(Path.Combine(template, ".gitignore"), "build/\n");
                string outDir = Path.Combine(root, "out dir");
                PluginRules.RenderTemplate(template, outDir, "Sample", "sample_id", "My Sample Display");
                Check.True(File.Exists(Path.Combine(outDir, "Sample.cpp")));
                string source = File.ReadAllText(Path.Combine(outDir, "Sample.cpp"));
                Check.Contains(source, "// Sample sample_id");
                Check.Contains(source, "\"My Sample Display\"");
                Check.False(source.Contains("Foo", StringComparison.Ordinal));
                Check.False(source.Contains("modid", StringComparison.Ordinal));
                Check.False(source.Contains("ModName", StringComparison.Ordinal));
                string script = File.ReadAllText(Path.Combine(outDir, "plugin.ps1"));
                Check.Contains(script, "$PluginId = 'sample_id'");
                Check.Contains(script, "$PluginName = 'Sample'");
                Check.False(script.Contains("modid", StringComparison.Ordinal));
                Check.Equal("name = \"My Sample Display\"\n", File.ReadAllText(Path.Combine(outDir, "descriptor.mod")));
                Check.True(File.Exists(Path.Combine(outDir, ".gitignore")));
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-plugin: plugin build config serialization, parse and save", () =>
        {
            var config = new PluginBuildConfig
            {
                PluginId = "example",
                Ck2seDir = "C:\\src\\ck2se",
                IncludeDir = "C:\\src\\ck2se\\ck2se\\include",
                ModsRoot = "C:\\mods\\Paradox Interactive\\Crusader Kings II\\mod",
                VsRoot = "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community",
            };
            string json = PluginBuildConfigRules.Serialize(config);
            Check.Contains(json, "\"version\": 1");
            Check.Contains(json, "\"pluginId\": \"example\"");
            Check.Contains(json, "\"includeDir\": \"C:\\\\src\\\\ck2se\\\\ck2se\\\\include\"");
            Check.Contains(json, "\"vsRoot\": \"C:\\\\Program Files\\\\Microsoft Visual Studio\\\\2022\\\\Community\"");
            PluginBuildConfig parsed = PluginBuildConfigRules.Parse(json, "test");
            Check.Equal(config.PluginId, parsed.PluginId);
            Check.Equal(config.Ck2seDir, parsed.Ck2seDir);
            Check.Equal(config.IncludeDir, parsed.IncludeDir);
            Check.Equal(config.ModsRoot, parsed.ModsRoot);
            Check.Equal(config.VsRoot, parsed.VsRoot);
            Check.Equal("example.build.json", PluginBuildConfigRules.FileName("example"));
            Check.Equal(
                Path.Combine("C:\\Local", "CK2SE", "example.build.json"),
                PluginBuildConfigRules.DefaultPath("example", "C:\\Local"));
            Check.Equal(Path.GetFullPath("custom.json"), PluginBuildConfigRules.ResolvePath("example", "custom.json"));

            PluginBuildConfig minimal = PluginBuildConfigRules.Parse("{\"includeDir\": \"a\", \"unknown\": 5}", "test");
            Check.Equal("a", minimal.IncludeDir);
            Check.Equal("", minimal.VsRoot);
            Check.Throws<BuildException>(() => PluginBuildConfigRules.Parse("{", "test"), "not valid JSON");
            Check.Throws<BuildException>(() => PluginBuildConfigRules.Parse("[]", "test"), "JSON object");
            Check.Throws<BuildException>(() => PluginBuildConfigRules.Parse("{\"includeDir\": 1}", "test"), "must be a string path");

            string unicodeJson = PluginBuildConfigRules.Serialize(new PluginBuildConfig
            {
                PluginId = "example",
                IncludeDir = "C:\\src\\jo\u00E3o & R&D\\include",
                ModsRoot = "C:\\mods\\jo\u00E3o's & R&D",
                VsRoot = "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community",
            });
            Check.Contains(unicodeJson, "jo\u00E3o & R&D");
            Check.False(unicodeJson.Contains("\\u00", StringComparison.Ordinal));
            PluginBuildConfig unicodeParsed = PluginBuildConfigRules.Parse(
                "{\"includeDir\": \"jo\\u00E3o \\u0026 R&D\", \"modsRoot\": \"C:\\\\mods\\\\R\\u0026D\"}",
                "test");
            Check.Equal("jo\u00E3o & R&D", unicodeParsed.IncludeDir);
            Check.Equal("C:\\mods\\R&D", unicodeParsed.ModsRoot);

            string root = Temp.Dir("ck2se-plugincfg-");
            try
            {
                string path = Path.Combine(root, "nested", "example.build.json");
                Check.Equal("", PluginBuildConfigRules.Load(path).IncludeDir);
                PluginBuildConfigRules.Save(path, config);
                PluginBuildConfig loaded = PluginBuildConfigRules.Load(path);
                Check.Equal(config.PluginId, loaded.PluginId);
                Check.Equal(config.Ck2seDir, loaded.Ck2seDir);
                Check.Equal(config.IncludeDir, loaded.IncludeDir);
                Check.Equal(config.ModsRoot, loaded.ModsRoot);
                Check.Equal(config.VsRoot, loaded.VsRoot);
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}

internal static class PluginCommandTests
{
    private static string RepoRoot()
    {
        DirectoryInfo? dir = new DirectoryInfo(AppContext.BaseDirectory);
        while (dir is not null)
        {
            if (File.Exists(Path.Combine(dir.FullName, "ck2se.cmd")) &&
                Directory.Exists(Path.Combine(dir.FullName, "ck2se", "include")))
            {
                return dir.FullName;
            }

            dir = dir.Parent;
        }

        throw new Exception("cannot locate the CK2SE repository root from the test binary location");
    }

    private static string ToolExe(string repoRoot)
    {
        string exe = Path.Combine(repoRoot, "tools", "Ck2se", "Build", "bin", "Release", "net10.0", "ck2se.exe");
        if (!File.Exists(exe))
        {
            throw new Exception($"ck2se.exe not found at '{exe}'; run 'ck2se build' first.");
        }

        return exe;
    }

    private static Dictionary<string, string?> TestEnvironment(string? buildConfig, string root)
    {
        return new Dictionary<string, string?>
        {
            ["CK2SE_BUILD_CONFIG"] = buildConfig,
            ["CK2SE_INCLUDE_DIR"] = null,
            ["CK2SE_VS_ROOT"] = null,
            ["CK2SE_MODS_ROOT"] = null,
            ["CK2SE_INSTALL_DIR"] = null,
            ["CK2SE_CONFIG"] = Path.Combine(root, "no-user-config.json"),
        };
    }

    private static (int Code, string Output) Run(
        string file,
        IReadOnlyList<string> arguments,
        string? workingDirectory = null,
        IReadOnlyDictionary<string, string?>? environment = null)
    {
        var startInfo = new ProcessStartInfo
        {
            FileName = file,
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            CreateNoWindow = true,
            StandardOutputEncoding = Encoding.UTF8,
            StandardErrorEncoding = Encoding.UTF8,
        };
        if (!string.IsNullOrEmpty(workingDirectory))
        {
            startInfo.WorkingDirectory = workingDirectory;
        }

        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        if (environment is not null)
        {
            foreach (KeyValuePair<string, string?> entry in environment)
            {
                if (entry.Value is null)
                {
                    startInfo.Environment.Remove(entry.Key);
                }
                else
                {
                    startInfo.Environment[entry.Key] = entry.Value;
                }
            }
        }

        using var process = new Process { StartInfo = startInfo };
        process.Start();
        var errorTask = process.StandardError.ReadToEndAsync();
        string stdout = process.StandardOutput.ReadToEnd();
        process.WaitForExit();
        return (process.ExitCode, stdout + errorTask.Result);
    }

    private static (int Code, string Output) RunCk2se(
        string repoRoot,
        IReadOnlyList<string> arguments,
        IReadOnlyDictionary<string, string?> environment)
    {
        return Run(ToolExe(repoRoot), arguments, repoRoot, environment);
    }

    private static void AssertOk((int Code, string Output) result, string label)
    {
        if (result.Code != 0)
        {
            throw new Exception($"{label} failed with exit code {result.Code}:\n{result.Output}");
        }
    }

    private static void AssertDllExports(string vsRoot, string dll)
    {
        string dumpbin = PluginRules.FindDumpbin(vsRoot);
        (int Code, string Output) result = Run(dumpbin, new[] { "/nologo", "/exports", dll });
        AssertOk(result, "dumpbin /exports " + dll);
        PluginRules.AssertPluginExports(result.Output, dll);
    }

    public static void Register(TestRunner runner)
    {
        runner.Add("new-mod: folder argument, derived id, display name with spaces, build and deploy", () =>
        {
            string repo = RepoRoot();
            string root = Temp.Dir("ck2se-newmod-");
            try
            {
                string project = Path.Combine(root, "my_test_mod");
                string modsRoot = Path.Combine(root, "Mods & R&D");
                string configPath = Path.Combine(root, "machine config", "my_test_mod.build.json");
                var env = TestEnvironment(configPath, root);

                Directory.CreateDirectory(project);
                File.WriteAllText(Path.Combine(project, "OldScaffold.cs"), "class OldScaffold {}\n");
                Directory.CreateDirectory(Path.Combine(project, "old-sub"));
                File.WriteAllText(Path.Combine(project, "old-sub", "old.txt"), "old\n");
                Directory.CreateDirectory(Path.Combine(project, ".git"));
                File.WriteAllText(Path.Combine(project, ".git", "HEAD"), "ref: refs/heads/main\n");

                (int Code, string Output) scaffold = RunCk2se(
                    repo,
                    new[] { "new-mod", project, "--name", "My Test Mod", "--mods-root", modsRoot, "--deploy", "--force" },
                    env);
                AssertOk(scaffold, "ck2se new-mod");
                Check.Contains(scaffold.Output, "name:     My Test Mod");
                Check.Contains(scaffold.Output, "id:       my_test_mod");
                Check.False(File.Exists(Path.Combine(project, "OldScaffold.cs")), "--force removes stale files");
                Check.False(Directory.Exists(Path.Combine(project, "old-sub")), "--force removes stale folders");
                Check.True(File.Exists(Path.Combine(project, ".git", "HEAD")), "--force keeps .git");

                Check.True(File.Exists(configPath), "new-mod must write the build config");
                ModBuildConfig config = ModBuildConfigRules.Load(configPath);
                Check.Equal("my_test_mod", config.ModId);
                Check.Equal(Path.GetFullPath(modsRoot), config.ModsRoot);

                foreach (string name in new[]
                         {
                             "my_test_mod.csproj", "my_test_mod.cs", "descriptor.mod", "launcher.mod",
                             "localisation/my_test_mod.csv", "mod.cmd", "mod.ps1", "mod.json", "README.md", ".gitignore",
                         })
                {
                    Check.True(File.Exists(Path.Combine(project, name)), $"scaffold is missing '{name}'");
                }

                Check.Contains(File.ReadAllText(Path.Combine(project, "descriptor.mod")), "name = \"My Test Mod\"");
                Check.Contains(File.ReadAllText(Path.Combine(project, "launcher.mod")), "name = \"My Test Mod\"");
                Check.Contains(File.ReadAllText(Path.Combine(project, "launcher.mod")), "path = \"mod/my_test_mod\"");
                Check.Contains(File.ReadAllText(Path.Combine(project, "my_test_mod.cs")), "namespace MyTestMod");
                Check.Contains(File.ReadAllText(Path.Combine(project, "my_test_mod.cs")), "class MyTestModMod");
                Check.Contains(File.ReadAllText(Path.Combine(project, "my_test_mod.cs")), "[Ck2NetMod(\"my_test_mod\")]");
                Check.Contains(File.ReadAllText(Path.Combine(project, "mod.json")), "my_test_mod.dll");
                Check.True(File.Exists(Path.Combine(project, "bin", "Release", "net10.0", "my_test_mod.dll")),
                    "the built assembly uses the mod id as its artifact name");

                foreach (string file in NewModRules.ExpectedDeployedFiles(modsRoot, "my_test_mod", "my_test_mod"))
                {
                    Check.True(File.Exists(file), $"deploy is missing '{file}'");
                }

                Check.True(File.Exists(Path.Combine(modsRoot, "my_test_mod", "ck2se", "net", "my_test_mod.dll")),
                    "the deployed assembly uses the mod id as its artifact name");

                Check.True(
                    Directory.Exists(Path.Combine(modsRoot, "my_test_mod")),
                    "the deployed mod folder uses the project folder name (the derived id)");
                Check.Contains(File.ReadAllText(Path.Combine(modsRoot, "my_test_mod.mod")), "path = \"mod/my_test_mod\"");

                string deployedStale = Path.Combine(modsRoot, "my_test_mod", "stale.txt");
                File.WriteAllText(deployedStale, "stale\n");
                (int Code, string Output) redeploy = Run(
                    "cmd.exe",
                    new[] { "/d", "/c", "call", Path.Combine(project, "mod.cmd"), "deploy", $"--config={configPath}" },
                    project,
                    env);
                AssertOk(redeploy, "mod.cmd deploy");
                Check.False(File.Exists(deployedStale), "mod.cmd deploy clears the deployed mod folder first");
                Check.True(
                    File.Exists(Path.Combine(modsRoot, "my_test_mod", "ck2se", "net", "my_test_mod.dll")),
                    "mod.cmd deploy writes the fresh mod after clearing");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-plugin: scaffold into a temp folder with spaces, build, deploy and verify exports", () =>
        {
            string repo = RepoRoot();
            string vsRoot = ToolchainDiscovery.FindVsInstall("");
            string root = Temp.Dir("ck2se-newplugin-");
            try
            {
                string project = Path.Combine(root, "Demo Plugin");
                string modsRoot = Path.Combine(root, "Mods & R&D");
                string configPath = Path.Combine(root, "machine config", "demo_plugin.build.json");
                var env = TestEnvironment(configPath, root);

                (int Code, string Output) scaffold = RunCk2se(
                    repo,
                    new[]
                    {
                        "new-plugin", project,
                        "--mods-root", modsRoot, "--ck2se", repo, "--vs-root", vsRoot, "--deploy",
                    },
                    env);
                AssertOk(scaffold, "ck2se new-plugin");

                Check.True(File.Exists(configPath), "new-plugin must write the build config");
                PluginBuildConfig config = PluginBuildConfigRules.Load(configPath);
                Check.Equal("demo_plugin", config.PluginId);
                Check.Equal(repo, config.Ck2seDir);
                Check.Equal(Path.Combine(repo, "ck2se", "include"), config.IncludeDir);
                Check.Equal(Path.GetFullPath(modsRoot), config.ModsRoot);
                Check.Equal(Path.GetFullPath(vsRoot), config.VsRoot);

                foreach (string name in new[] { "demo_plugin.cpp", "descriptor.mod", "launcher.mod", "plugin.cmd", "plugin.ps1", "README.md", ".gitignore" })
                {
                    Check.True(File.Exists(Path.Combine(project, name)), $"scaffold is missing '{name}'");
                }

                string source = File.ReadAllText(Path.Combine(project, "demo_plugin.cpp"));
                Check.Contains(source, "kPluginName = \"Demo Plugin\"");
                Check.Contains(source, "load: Demo Plugin ready");
                Check.Contains(File.ReadAllText(Path.Combine(project, "launcher.mod")), "name = \"Demo Plugin\"");
                Check.Contains(File.ReadAllText(Path.Combine(project, "launcher.mod")), "path = \"mod/demo_plugin\"");
                Check.Contains(File.ReadAllText(Path.Combine(project, "descriptor.mod")), "name = \"Demo Plugin\"");
                Check.Contains(File.ReadAllText(Path.Combine(project, "plugin.ps1")), "$PluginId = 'demo_plugin'");
                Check.Contains(File.ReadAllText(Path.Combine(project, "plugin.ps1")), "$PluginName = 'demo_plugin'");
                Check.Contains(File.ReadAllText(Path.Combine(project, "README.md")), "# Demo Plugin");

                string[] forbiddenPaths = { repo, vsRoot, Path.GetFullPath(modsRoot), root };
                string[] textExtensions = { ".cpp", ".h", ".cmd", ".ps1", ".md", ".mod", ".json", ".txt" };
                foreach (string file in Directory.EnumerateFiles(project, "*", SearchOption.AllDirectories))
                {
                    string relative = Path.GetRelativePath(project, file);
                    if (relative.StartsWith("build" + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
                    {
                        continue;
                    }

                    if (Path.GetFileName(file) != ".gitignore" && !textExtensions.Contains(Path.GetExtension(file), StringComparer.OrdinalIgnoreCase))
                    {
                        continue;
                    }

                    string text = File.ReadAllText(file);
                    foreach (string forbidden in forbiddenPaths)
                    {
                        Check.False(
                            text.Contains(forbidden, StringComparison.OrdinalIgnoreCase),
                            $"{relative} records the machine path '{forbidden}'");
                    }

                    Check.False(text.Contains("modid", StringComparison.Ordinal), $"{relative} still holds the modid token");
                    Check.False(text.Contains("Foo", StringComparison.Ordinal), $"{relative} still holds the Foo token");
                    Check.False(text.Contains("ModName", StringComparison.Ordinal), $"{relative} still holds the ModName token");
                }

                string dll = Path.Combine(project, "build", "demo_plugin.dll");
                Check.True(File.Exists(dll), "the scaffolded plugin DLL was not built");
                AssertDllExports(vsRoot, dll);

                foreach (string file in PluginRules.ExpectedDeployedFiles(modsRoot, "demo_plugin", "demo_plugin"))
                {
                    Check.True(File.Exists(file), $"deploy is missing '{file}'");
                }

                AssertDllExports(vsRoot, Path.Combine(modsRoot, "demo_plugin", "ck2se", "plugins", "demo_plugin.dll"));

                File.WriteAllText(Path.Combine(project, "demo_plugin.json"), "{ \"demo\": true }\n");
                string deployedStale = Path.Combine(modsRoot, "demo_plugin", "ck2se", "plugins", "stale.dll");
                File.WriteAllText(deployedStale, "stale\n");
                (int Code, string Output) deploy = Run(
                    "cmd.exe",
                    new[] { "/d", "/c", "call", Path.Combine(project, "plugin.cmd"), "deploy", $"--config={configPath}" },
                    project,
                    env);
                AssertOk(deploy, "plugin.cmd deploy");
                Check.False(File.Exists(deployedStale), "plugin.cmd deploy clears the deployed mod folder first");
                Check.True(
                    File.Exists(Path.Combine(modsRoot, "demo_plugin", "ck2se", "plugins", "demo_plugin.json")),
                    "plugin.cmd deploy must copy the optional demo_plugin.json beside the DLL");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-plugin: plugin.cmd configure rediscovers paths on a fresh clone", () =>
        {
            string repo = RepoRoot();
            string root = Temp.Dir("ck2se-plugin-fresh-");
            try
            {
                string project = Path.Combine(root, "Fresh Plugin");
                string modsRoot = Path.Combine(root, "mods folder");
                string envModsRoot = Path.Combine(root, "env mods");
                PluginRules.RenderTemplate(Path.Combine(repo, "ck2se", "templates", "ck2plugin"), project, "fresh_plugin", "fresh_plugin", "Fresh Display");

                // A release install layout holds the plugin headers under include\.
                string install = Path.Combine(root, "ck2se install");
                string installInclude = Path.Combine(install, "include");
                Directory.CreateDirectory(installInclude);
                foreach (string header in new[] { "ck2se_plugin_api.h", "ck2se_hook.h" })
                {
                    File.Copy(Path.Combine(repo, "ck2se", "include", header), Path.Combine(installInclude, header));
                }

                string cmdPath = Path.Combine(project, "plugin.cmd");
                string cfg1 = Path.Combine(root, "cfg1.json");
                var env = TestEnvironment(null, root);

                (int Code, string Output) configure = Run(
                    "cmd.exe",
                    new[] { "/d", "/c", "call", cmdPath, "configure", "--yes", $"--ck2se={install}", $"--mods-root={modsRoot}", $"--config={cfg1}" },
                    project,
                    env);
                AssertOk(configure, "plugin.cmd configure (install layout)");
                PluginBuildConfig first = PluginBuildConfigRules.Load(cfg1);
                Check.Equal("fresh_plugin", first.PluginId);
                Check.Equal(Path.GetFullPath(install), first.Ck2seDir);
                Check.Equal(Path.GetFullPath(installInclude), first.IncludeDir);
                Check.Equal(Path.GetFullPath(modsRoot), first.ModsRoot);
                Check.True(first.VsRoot.Length > 0, "configure must discover the Visual Studio install");
                Check.True(Directory.Exists(Path.Combine(first.VsRoot, "VC", "Tools", "MSVC")), "configure resolved a Visual Studio folder with the MSVC toolset");

                (int Code, string Output) show = Run(
                    "cmd.exe",
                    new[] { "/d", "/c", "call", cmdPath, "show", $"--config={cfg1}" },
                    project,
                    env);
                AssertOk(show, "plugin.cmd show");
                Check.Contains(show.Output, "includeDir: " + first.IncludeDir);
                Check.Contains(show.Output, "vsRoot:     " + first.VsRoot);
                Check.Contains(show.Output, cfg1);

                string cfg2 = Path.Combine(root, "cfg2.json");
                configure = Run(
                    "cmd.exe",
                    new[] { "/d", "/c", "call", cmdPath, "configure", "--yes", $"--ck2se={repo}", $"--mods-root={modsRoot}", $"--config={cfg2}" },
                    project,
                    env);
                AssertOk(configure, "plugin.cmd configure (checkout)");
                PluginBuildConfig second = PluginBuildConfigRules.Load(cfg2);
                Check.Equal(Path.Combine(repo, "ck2se", "include"), second.IncludeDir);
                Check.Equal(Path.GetFullPath(repo), second.Ck2seDir);
                Check.Equal(Path.GetFullPath(modsRoot), second.ModsRoot);

                (int Code, string Output) build = Run(
                    "cmd.exe",
                    new[] { "/d", "/c", "call", cmdPath, "build", $"--config={cfg2}" },
                    project,
                    env);
                AssertOk(build, "plugin.cmd build");
                string dll = Path.Combine(project, "build", "fresh_plugin.dll");
                Check.True(File.Exists(dll), "plugin.cmd build did not write build\\fresh_plugin.dll");
                AssertDllExports(second.VsRoot, dll);
                Check.False(Directory.Exists(modsRoot), "plugin.cmd build must not deploy");

                var deployEnv = TestEnvironment(null, root);
                deployEnv["CK2SE_MODS_ROOT"] = envModsRoot;
                (int Code, string Output) deploy = Run(
                    "cmd.exe",
                    new[] { "/d", "/c", "call", cmdPath, "deploy", $"--config={cfg2}" },
                    project,
                    deployEnv);
                AssertOk(deploy, "plugin.cmd deploy (CK2SE_MODS_ROOT)");
                foreach (string file in PluginRules.ExpectedDeployedFiles(envModsRoot, "fresh_plugin", "fresh_plugin"))
                {
                    Check.True(File.Exists(file), $"CK2SE_MODS_ROOT deploy is missing '{file}'");
                }

                Check.False(Directory.Exists(modsRoot), "CK2SE_MODS_ROOT must win over the saved modsRoot");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });

        runner.Add("new-plugin: dry-run writes nothing and a non-empty output folder needs --force", () =>
        {
            string repo = RepoRoot();
            string vsRoot = ToolchainDiscovery.FindVsInstall("");
            string root = Temp.Dir("ck2se-plugin-dry-");
            try
            {
                string project = Path.Combine(root, "Dry Plugin");
                string configPath = Path.Combine(root, "dry_plugin.build.json");
                var env = TestEnvironment(configPath, root);

                (int Code, string Output) dry = RunCk2se(
                    repo,
                    new[] { "new-plugin", project, "--id", "dry_plugin", "--mods-root", Path.Combine(root, "mods"), "--ck2se", repo, "--vs-root", vsRoot, "--dry-run" },
                    env);
                AssertOk(dry, "new-plugin --dry-run");
                Check.Contains(dry.Output, "dry-run new-plugin");
                Check.False(Directory.Exists(project), "--dry-run must not scaffold");
                Check.False(File.Exists(configPath), "--dry-run must not write the build config");

                Directory.CreateDirectory(project);
                File.WriteAllText(Path.Combine(project, "keep.txt"), "x");
                (int Code, string Output) conflict = RunCk2se(
                    repo,
                    new[] { "new-plugin", project, "--id", "dry_plugin", "--ck2se", repo, "--vs-root", vsRoot },
                    env);
                Check.True(conflict.Code != 0, "new-plugin must refuse a non-empty folder without --force");
                Check.Contains(conflict.Output, "--force");
                Check.False(File.Exists(configPath), "a refused scaffold must not write the build config");

                (int Code, string Output) forcedDry = RunCk2se(
                    repo,
                    new[] { "new-plugin", project, "--id", "dry_plugin", "--ck2se", repo, "--vs-root", vsRoot, "--force", "--dry-run" },
                    env);
                AssertOk(forcedDry, "new-plugin --force --dry-run");
                Check.Contains(forcedDry.Output, "dry-run new-plugin");
                Check.True(File.Exists(Path.Combine(project, "keep.txt")), "--force --dry-run must not clear the folder");
                Check.False(File.Exists(configPath), "--force --dry-run must not write the build config");

                (int Code, string Output) forced = RunCk2se(
                    repo,
                    new[] { "new-plugin", project, "--id", "dry_plugin", "--ck2se", repo, "--vs-root", vsRoot, "--force" },
                    env);
                AssertOk(forced, "new-plugin --force");
                Check.False(File.Exists(Path.Combine(project, "keep.txt")), "--force clears the existing output folder");
                Check.True(File.Exists(Path.Combine(project, "dry_plugin.cpp")), "--force scaffolds the plugin project");
            }
            finally
            {
                Directory.Delete(root, true);
            }
        });
    }
}
