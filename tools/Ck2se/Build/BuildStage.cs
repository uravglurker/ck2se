using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;
using System.Threading.Tasks;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private const string BuiltArtifactMissingHint = "Run 'ck2se build' first.";

    private void InvokeCMakeConfigure()
    {
        var configureArgs = new List<string> { "--preset", "default" };
        if (!string.IsNullOrEmpty(Toolchain.HostPackNativeDir))
        {
            configureArgs.Add($"-DCK2NET_NETHOST_DIR={Toolchain.HostPackNativeDir}");
        }

        configureArgs.Add($"-DCK2SE_VERSION={Toolchain.ReleaseVersion}");
        configureArgs.Add($"-DCK2SE_CLI_EXE={PathOf("tools", "Ck2se", "Build", "bin", "Release", "net10.0", "ck2se.exe")}");
        InvokeTool("configure: cmake --preset default", Toolchain.CMakeExe, configureArgs);
    }

    private void InvokeToolProjects()
    {
        var builds = new (string Label, string[] Args)[]
        {
            ("dotnet build generator tools",
                new[] { "build", PathOf("tools", "Ck2se", "ToolsTests", "Ck2se.ToolsTests.csproj"),
                        "-c", Toolchain.DotnetConfig, "--nologo" }),
            ("dotnet build publication gate",
                new[] { "build", PathOf("tools", "publication-gate", "PublicationGate.csproj"),
                        "-c", Toolchain.DotnetConfig, "--nologo" }),
            // The CLI executable is running this build; skip project references so the
            // BuildTests build never tries to overwrite the locked ck2se.exe.
            ("dotnet build build tool tests",
                new[] { "build", PathOf("tools", "Ck2se", "BuildTests", "Ck2se.BuildTests.csproj"),
                        "-c", Toolchain.DotnetConfig, "--nologo", "--no-dependencies" }),
        };
        if (DryRun)
        {
            foreach ((string label, string[] arguments) in builds)
            {
                InvokeTool(label, Toolchain.DotnetExe, arguments);
            }

            return;
        }

        string fingerprint = ComputeTreeFingerprint(
            new[]
            {
                "tools/Ck2se/Build", "tools/Ck2se/Tools", "tools/Ck2se/ToolsTests",
                "tools/Ck2se/BuildTests", "tools/publication-gate",
            },
            null,
            new[] { "Directory.Build.props", "global.json", "VERSION" },
            "dotnet=" + Toolchain.DotnetVersion + ";config=" + Toolchain.DotnetConfig);
        string[] outputs =
        {
            Toolchain.ToolsDll,
            Toolchain.ToolsTestsDll,
            PathOf("tools", "publication-gate", "bin", Toolchain.DotnetConfig, "net10.0", "PublicationGate.dll"),
            Toolchain.BuildTestsDll,
        };
        if (TryUseStamp("tool-projects", fingerprint, outputs))
        {
            WriteLine("[build] tool projects up to date; skipping dotnet build");
            return;
        }

        Task<(int Code, string Output)>[] tasks = builds
            .Select(build => Task.Run(() => RunCapturedTool(Toolchain.DotnetExe, build.Args, RepoRoot)))
            .ToArray();
        Task.WaitAll(tasks);
        for (int i = 0; i < builds.Length; i++)
        {
            PrintCapturedTool(builds[i].Label, tasks[i].Result.Code, tasks[i].Result.Output);
        }

        SaveStamp("tool-projects", fingerprint);
    }

    private void InvokeGeneratorGates()
    {
        var gates = new (string Command, string[] Flags)[]
        {
            ("gen-abi", new[] { "--check" }),
            ("gen-scope-links", new[] { "--check" }),
            ("gen-override-table", new[] { "--check" }),
            ("gen-key-precedence", new[] { "--check" }),
            ("gen-keybind-actions", new[] { "--check" }),
            ("gen-content", new[] { "--check" }),
            ("import-base-members", new[] { "--check" }),
            ("gen-base-types", new[] { "--check", "--coverage" }),
            ("gen-native-keys", new[] { "--check", "--coverage" }),
            ("check-base-coverage", Array.Empty<string>()),
        };
        if (DryRun)
        {
            foreach ((string command, string[] flags) in gates)
            {
                var toolArgs = new List<string> { Toolchain.ToolsDll, command };
                toolArgs.AddRange(flags);
                string label = $"generator gate: {command} {string.Join(" ", flags)}".Trim();
                InvokeTool(label, Toolchain.DotnetExe, toolArgs);
            }

            return;
        }

        var runs = gates.Select(gate =>
        {
            var toolArgs = new List<string> { Toolchain.ToolsDll, gate.Command };
            toolArgs.AddRange(gate.Flags);
            return (gate.Command, gate.Flags, Args: toolArgs.ToArray());
        }).ToArray();
        Task<(int Code, string Output)>[] tasks = runs
            .Select(run => Task.Run(() => RunCapturedTool(Toolchain.DotnetExe, run.Args, RepoRoot)))
            .ToArray();
        Task.WaitAll(tasks);
        int passed = 0;
        for (int i = 0; i < gates.Length; i++)
        {
            (string command, string[] flags) = gates[i];
            string hint = $"Committed generated outputs differ from the inputs; regenerate with: dotnet \"{Toolchain.ToolsDll}\" {command}";
            string label = $"generator gate: {command} {string.Join(" ", flags)}".Trim();
            PrintCapturedTool(label, tasks[i].Result.Code, tasks[i].Result.Output, hint);
            passed += 1;
        }

        WriteLine($"[build] generator gates: {passed}/{gates.Length} passed");
    }

    // The tooltip wrapper lives on the definition side (Event, Decision, EventOption),
    // never on a body-side type: an effect body describes nothing, so a Character or
    // Scope member would promise text native code cannot produce.
    private void InvokeTooltipPlacementGate()
    {
        string[] files = { "ck2net\\Api\\Entities\\Character.cs", "ck2net\\Api\\Entities\\Character.g.cs", "ck2net\\Api\\Scope.cs" };
        if (DryRun)
        {
            WriteLine($"[build] dry-run: ck2net tooltip placement gate ({files.Length} files)");
            return;
        }

        foreach (string file in files)
        {
            string path = PathOf(file.Split('\\'));
            if (!File.Exists(path))
            {
                throw new BuildException($"ck2net tooltip placement gate: missing {file}");
            }

            string text = File.ReadAllText(path);
            if (text.IndexOf("EffectTooltip", StringComparison.OrdinalIgnoreCase) >= 0)
            {
                throw new BuildException($"ck2net tooltip placement gate: {file} exposes EffectTooltip; the wrapper belongs on Event/Decision/EventOption.");
            }
        }

        WriteLine($"[build] ck2net tooltip placement gate: {files.Length} files checked, 0 violations");
    }

    private void InvokeNativeBuild()
    {
        string fingerprint = NativeFingerprint();
        string[] nativeOutputs = NativeOutputs();
        if (Options.Targets.Count == 0 && !Options.Configure && !DryRun &&
            TryUseStamp("native-" + Config, fingerprint, nativeOutputs))
        {
            WriteLine("[build] native build up to date; skipping cmake --build");
            return;
        }

        string cache = PathOf("build", "CMakeCache.txt");
        bool needConfigure = Options.Configure || !File.Exists(cache);
        if (!needConfigure)
        {
            string cachedVersion = "";
            string[] lines;
            try
            {
                lines = File.ReadAllLines(cache);
            }
            catch (IOException)
            {
                lines = Array.Empty<string>();
            }
            catch (UnauthorizedAccessException)
            {
                lines = Array.Empty<string>();
            }

            foreach (string line in lines)
            {
                Match match = Regex.Match(line, "^CK2SE_VERSION:[A-Z]+=(.*)$");
                if (match.Success)
                {
                    cachedVersion = match.Groups[1].Value.Trim();
                    break;
                }
            }

            if (!string.Equals(cachedVersion, Toolchain.ReleaseVersion, StringComparison.OrdinalIgnoreCase))
            {
                needConfigure = true;
            }
        }

        if (needConfigure)
        {
            InvokeCMakeConfigure();
        }

        var buildArgs = new List<string> { "--build", "--preset", Preset };
        if (!DryRun)
        {
            buildArgs.Add("--parallel");
        }

        foreach (string name in Options.Targets)
        {
            buildArgs.Add("--target");
            buildArgs.Add(name);
        }

        InvokeTool($"native build: cmake --build --preset {Preset}", Toolchain.CMakeExe, buildArgs);
        if (Options.Targets.Count == 0 && !DryRun)
        {
            SaveStamp("native-" + Config, fingerprint);
        }
    }

    // Stages the runtime files the build tree needs for `ck2se start` to work like an
    // install: the address library and managed host payload beside ck2se.dll/plugins.
    private void InvokeStageStartRuntime()
    {
        string binRoot = PathOf("build", "bin", Config);
        string alSource = PathOf("ck2al", "dist", "ck2al-3-3-3-0.bin");
        string managedSource = Path.Combine(binRoot, "ck2net", "managed");
        string managedTarget = Path.Combine(binRoot, "plugins", "managed");
        string[] managedFiles =
        {
            "ck2net.api.dll", "ck2net.host.dll", "ck2net.host.deps.json",
            "ck2net.host.runtimeconfig.json",
        };
        if (DryRun)
        {
            WriteLine("[build] dry-run: stage the CK2AL address library and plugins\\managed in build\\bin\\<Config>");
            return;
        }

        if (!File.Exists(alSource))
        {
            throw new BuildException($"address library not found at '{alSource}'.");
        }

        SyncCopyFile(alSource, Path.Combine(binRoot, "ck2al-3-3-3-0.bin"));
        Directory.CreateDirectory(managedTarget);
        foreach (string name in managedFiles)
        {
            string source = Path.Combine(managedSource, name);
            if (!File.Exists(source))
            {
                throw new BuildException($"managed payload is missing '{source}'. {BuiltArtifactMissingHint}");
            }

            SyncCopyFile(source, Path.Combine(managedTarget, name));
        }
    }

    private void InvokeHostBuild(bool run)
    {
        HostBuild(clean: false, run: run);
    }

    // Stages the managed host payload and the Good/Bad fixture mods where the
    // ck2net plugin harness reads them (tests\ck2net\managed and tests\mods).
    private void StagePluginHarnessPayload()
    {
        if (DryRun)
        {
            WriteLine("[build] dry-run: stage the ck2net plugin harness managed payload and fixture mods");
            return;
        }

        string binRoot = PathOf("build", "bin", Config);
        string hostManaged = Path.Combine(binRoot, "ck2net", "managed");
        string testDir = Path.Combine(binRoot, "tests");
        string plugins = Path.Combine(testDir, "ck2net");
        string[] managedFiles =
        {
            "ck2net.host.dll", "ck2net.host.deps.json",
            "ck2net.host.runtimeconfig.json", "ck2net.api.dll",
        };
        foreach (string name in managedFiles)
        {
            string source = Path.Combine(hostManaged, name);
            if (!File.Exists(source))
            {
                throw new BuildException($"managed payload is missing '{source}'. {BuiltArtifactMissingHint}");
            }
        }

        if (!Directory.Exists(testDir))
        {
            throw new BuildException($"test output directory not found: '{testDir}'. {BuiltArtifactMissingHint}");
        }

        Directory.CreateDirectory(plugins);
        string pluginManaged = Path.Combine(plugins, "managed");
        Directory.CreateDirectory(pluginManaged);
        foreach (string name in managedFiles)
        {
            SyncCopyFile(Path.Combine(hostManaged, name), Path.Combine(pluginManaged, name));
        }

        string fixturesRoot = PathOf("build", "ck2net-fixtures", "mods");
        var fixtures = new (string Name, string Assembly, string SourceDir)[]
        {
            ("boredom", "Good", Path.Combine(fixturesRoot, "good")),
            ("rejected", "Bad", Path.Combine(fixturesRoot, "bad")),
        };
        foreach ((string name, string assembly, string sourceDir) in fixtures)
        {
            string target = Path.Combine(testDir, "mods", name, "ck2se", "net");
            Directory.CreateDirectory(target);
            var expected = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            foreach (string suffix in new[] { ".dll", ".deps.json" })
            {
                string file = assembly + suffix;
                string source = Path.Combine(sourceDir, file);
                if (!File.Exists(source))
                {
                    throw new BuildException($"plugin harness fixture file is missing: '{source}'. {BuiltArtifactMissingHint}");
                }

                expected.Add(file);
                SyncCopyFile(source, Path.Combine(target, file));
            }

            foreach (string existing in Directory.EnumerateFiles(target, "*", SearchOption.TopDirectoryOnly))
            {
                if (!expected.Contains(Path.GetFileName(existing)) &&
                    !string.Equals(Path.GetFileName(existing), "ck2net.api.dll", StringComparison.OrdinalIgnoreCase))
                {
                    SyncDeleteIfUnlocked(existing, testDir);
                }
            }

            if (File.Exists(Path.Combine(target, "ck2net.api.dll")))
            {
                throw new BuildException($"fixture '{assembly}' ships ck2net.api.dll; the host provides it.");
            }
        }
    }

    private void InvokePluginHarness()
    {
        StagePluginHarnessPayload();
        string binRoot = PathOf("build", "bin", Config);
        string testDir = Path.Combine(binRoot, "tests");
        string plugins = Path.Combine(testDir, "ck2net");
        string goodNet = Path.Combine(testDir, "mods", "boredom", "ck2se", "net");
        string badNet = Path.Combine(testDir, "mods", "rejected", "ck2se", "net");
        string manifest = PathOf("ck2al", "gen", "out", "ck2al-manifest.csv");
        string harness = Path.Combine(testDir, "ck2net_plugin_test.exe");
        string pluginDll = Path.Combine(plugins, "ck2net.dll");
        string gate = Path.Combine(testDir, "registry_gate_test.exe");
        if (!DryRun)
        {
            if (!File.Exists(manifest))
            {
                throw new BuildException($"CK2AL manifest not found at '{manifest}'.");
            }

            if (!File.Exists(harness))
            {
                throw new BuildException($"ck2net_plugin_test.exe not found at '{harness}'. {BuiltArtifactMissingHint}");
            }

            if (!File.Exists(pluginDll))
            {
                throw new BuildException($"ck2net.dll harness build not found at '{pluginDll}'. {BuiltArtifactMissingHint}");
            }

            if (!File.Exists(gate))
            {
                throw new BuildException($"registry_gate_test.exe not found at '{gate}'. {BuiltArtifactMissingHint}");
            }
        }

        string imageArgument = "--skip-image";
        string label = "ck2net plugin harness (game-free)";
        string mode = "game-free";
        if (Options.GameRequested)
        {
            if (string.IsNullOrEmpty(GameExe))
            {
                throw new BuildException(GameBuild.NoGameExe());
            }

            if (!File.Exists(GameExe))
            {
                throw new BuildException(GameBuild.MissingGameExe(GameExe, "test --game plugin harness"));
            }

            imageArgument = Path.GetFullPath(GameExe);
            label = "ck2net plugin harness (image-gated)";
            mode = "image-gated";
        }
        else
        {
            WriteLine(
                "[build] note: the ck2net plugin harness runs game-free (--skip-image); pass " +
                "'--game' (saved/configured CK2game.exe) or '--game <CK2game.exe>' to also run its image-gated " +
                "real-evaluator proof.");
        }

        InvokeTool(
            label,
            harness,
            new[] { pluginDll, testDir, goodNet, badNet, manifest, imageArgument });
        if (!DryRun)
        {
            Match? match = LastOutputMatch(@"^(\d+) check\(s\), (\d+) failure\(s\)\s*$");
            if (match is not null)
            {
                AddSuiteResult($"ck2net plugin harness ({mode})", $"{match.Groups[1].Value} check(s), {match.Groups[2].Value} failure(s)");
            }
            else
            {
                AddSuiteResult($"ck2net plugin harness ({mode})", "passed");
            }
        }

        InvokeTool("registry gate harness", gate, Array.Empty<string>());
        if (!DryRun)
        {
            Match? match = LastOutputMatch(@"^(\d+) check\(s\), (\d+) failure\(s\)\s*$");
            if (match is not null)
            {
                AddSuiteResult("registry gate harness", $"{match.Groups[1].Value} check(s), {match.Groups[2].Value} failure(s)");
            }
            else
            {
                AddSuiteResult("registry gate harness", "passed");
            }
        }
    }

    private string CopyTemplateCheckSource()
    {
        string source = PathOf("ck2net", "templates", "ck2net");
        string destination = PathOf("build", "template-check", "Foo");
        if (!Directory.Exists(source))
        {
            throw new BuildException($"template not found at '{source}'.");
        }

        if (Directory.Exists(destination))
        {
            Directory.Delete(destination, true);
        }

        Directory.CreateDirectory(destination);
        foreach (string file in Directory.EnumerateFiles(source, "*", SearchOption.AllDirectories))
        {
            string relative = Path.GetRelativePath(source, file);
            if (Regex.IsMatch(relative, @"^(bin|obj)\\", RegexOptions.IgnoreCase) ||
                Regex.IsMatch(relative, @"^\.template\.config\\", RegexOptions.IgnoreCase))
            {
                continue;
            }

            string target = Path.Combine(destination, relative);
            string? parent = Path.GetDirectoryName(target);
            if (!string.IsNullOrEmpty(parent))
            {
                Directory.CreateDirectory(parent);
            }

            File.Copy(file, target, true);
        }

        return destination;
    }

    private void InvokeTemplateBuild()
    {
        string templateCheck = PathOf("build", "template-check");
        string destination = Path.Combine(templateCheck, "Foo");
        string apiDir = Path.Combine(templateCheck, "jo\u00E3o & R&D api");
        string modsRoot = Path.Combine(templateCheck, "jo\u00E3o's & R&D mods");
        string envModsRoot = Path.Combine(templateCheck, "R&D env mods");
        string staleModsRoot = Path.Combine(templateCheck, "config mods");
        string configPath = Path.Combine(templateCheck, "Foo.build.json");
        string escapedConfigPath = Path.Combine(templateCheck, "Foo.escaped.build.json");
        string staleConfigPath = Path.Combine(templateCheck, "Foo.stale.build.json");
        string? savedCk2seDir = Environment.GetEnvironmentVariable("CK2SE_DIR");
        string? savedModsRoot = Environment.GetEnvironmentVariable("CK2SE_MODS_ROOT");
        string fingerprint = ComputeTreeFingerprint(
            new[] { "ck2net/templates/ck2net", "tools/Ck2se/Build" },
            null,
            new[] { "Directory.Build.props", "global.json", "VERSION" },
            "dotnet=" + Toolchain.DotnetVersion +
            ";api=" + InfoFingerprint(Path.Combine(Toolchain.ManagedDir, "ck2net.api.dll")));
        string[] stampOutputs =
        {
            configPath,
            Path.Combine(destination, "mod.cmd"),
            Path.Combine(modsRoot, "modid.mod"),
            Path.Combine(envModsRoot, "modid", "ck2se", "net", "Foo.dll"),
        };
        if (!DryRun && TryUseStamp("template-check", fingerprint, stampOutputs))
        {
            WriteLine("[build] template build check up to date; skipping");
            return;
        }

        if (DryRun)
        {
            WriteLine("[build] dry-run: copy ck2net\\templates\\ck2net to build\\template-check\\Foo (no bin/obj)");
        }
        else
        {
            if (Directory.Exists(templateCheck))
            {
                Directory.Delete(templateCheck, true);
            }
            else if (File.Exists(templateCheck))
            {
                File.Delete(templateCheck);
            }

            destination = CopyTemplateCheckSource();
            Directory.CreateDirectory(apiDir);
            File.Copy(Path.Combine(Toolchain.ManagedDir, "ck2net.api.dll"), Path.Combine(apiDir, "ck2net.api.dll"), true);
            if (!File.Exists(Path.Combine(destination, ".gitignore")))
            {
                throw new BuildException("template build check: the copied template has no .gitignore.");
            }

            File.WriteAllText(configPath, "{ this is not valid json\n", new UTF8Encoding(false));
        }

        try
        {
            Environment.SetEnvironmentVariable("CK2SE_DIR", null);
            Environment.SetEnvironmentVariable("CK2SE_MODS_ROOT", null);

            string project = Path.Combine(destination, "Foo.csproj");
            string modCmd = Path.Combine(destination, "mod.cmd");

            // configure must overwrite the malformed config file; the Unicode and &
            // characters exercise JSON escape handling end to end.
            InvokeTool(
                "template configure check",
                "cmd.exe",
                new[]
                {
                    "/d", "/c", "call", modCmd, "configure", "--yes",
                    $"--ck2se={RepoRoot}",
                    $"--api-dir={apiDir}",
                    $"--mods-root={modsRoot}",
                    $"--dotnet={Toolchain.DotnetExe}",
                    $"--config={configPath}",
                },
                workingDirectory: destination);
            if (!DryRun)
            {
                ModBuildConfig written = ModBuildConfigRules.Load(configPath);
                if (!string.Equals(written.ModId, "modid", StringComparison.Ordinal) ||
                    !string.Equals(written.ApiDir, apiDir, StringComparison.OrdinalIgnoreCase) ||
                    !string.Equals(written.ModsRoot, modsRoot, StringComparison.OrdinalIgnoreCase))
                {
                    throw new BuildException(
                        $"template configure check wrote unexpected values to '{configPath}' (modId '{written.ModId}', apiDir '{written.ApiDir}', modsRoot '{written.ModsRoot}').");
                }
            }

            // A default build compiles only: DeployMod is opt-in, so the redirected ModsRoot
            // must stay absent even with explicit properties.
            InvokeTool(
                "template build check",
                Toolchain.DotnetExe,
                new[]
                {
                    "build", project, "-c", Toolchain.DotnetConfig, "--nologo",
                    $"-p:Ck2NetApiDir={apiDir}",
                    $"-p:ModsRoot={modsRoot}",
                });
            if (!DryRun && Directory.Exists(modsRoot))
            {
                throw new BuildException(
                    $"template build check wrote to ModsRoot '{modsRoot}' without -p:DeployMod=true; deploy must stay opt-in.");
            }

            // Plain MSBuild reads the same build config: Ck2NetApiDir and ModsRoot come
            // from the JSON without -p: flags or environment variables.
            InvokeTool(
                "template config api check",
                Toolchain.DotnetExe,
                new[]
                {
                    "msbuild", project, "-nologo",
                    $"-p:Ck2NetBuildConfig={configPath}",
                    "-getProperty:Ck2NetApiDir",
                });
            if (!DryRun && !string.Equals(LastOutputText.Trim(), apiDir, StringComparison.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"template config api check resolved Ck2NetApiDir '{LastOutputText.Trim()}' instead of '{apiDir}' from '{configPath}'.");
            }

            InvokeTool(
                "template config modsroot check",
                Toolchain.DotnetExe,
                new[]
                {
                    "msbuild", project, "-nologo",
                    $"-p:Ck2NetBuildConfig={configPath}",
                    "-getProperty:ModsRoot",
                });
            if (!DryRun && !string.Equals(LastOutputText.Trim(), modsRoot, StringComparison.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"template config modsroot check resolved ModsRoot '{LastOutputText.Trim()}' instead of '{modsRoot}' from '{configPath}'.");
            }

            // Legacy or hand-written configs may use JSON \uXXXX escapes; MSBuild
            // decodes them the same as literal UTF-8 characters.
            if (!DryRun)
            {
                string escapedJson = JsonSerializer.Serialize(new Dictionary<string, string>
                {
                    ["apiDir"] = apiDir,
                    ["modsRoot"] = modsRoot,
                }) + "\n";
                if (!escapedJson.Contains("\\u", StringComparison.Ordinal))
                {
                    throw new BuildException(
                        "template escaped config check: default JSON encoding produced no \\uXXXX escapes to test.");
                }

                File.WriteAllText(escapedConfigPath, escapedJson, new UTF8Encoding(false));
            }

            InvokeTool(
                "template escaped config api check",
                Toolchain.DotnetExe,
                new[]
                {
                    "msbuild", project, "-nologo",
                    $"-p:Ck2NetBuildConfig={escapedConfigPath}",
                    "-getProperty:Ck2NetApiDir",
                });
            if (!DryRun && !string.Equals(LastOutputText.Trim(), apiDir, StringComparison.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"template escaped config api check resolved Ck2NetApiDir '{LastOutputText.Trim()}' instead of '{apiDir}' from '{escapedConfigPath}'.");
            }

            InvokeTool(
                "template escaped config modsroot check",
                Toolchain.DotnetExe,
                new[]
                {
                    "msbuild", project, "-nologo",
                    $"-p:Ck2NetBuildConfig={escapedConfigPath}",
                    "-getProperty:ModsRoot",
                });
            if (!DryRun && !string.Equals(LastOutputText.Trim(), modsRoot, StringComparison.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"template escaped config modsroot check resolved ModsRoot '{LastOutputText.Trim()}' instead of '{modsRoot}' from '{escapedConfigPath}'.");
            }

            // The project tool builds without deploying, then deploys into the config's ModsRoot.
            InvokeTool(
                "template mod build check",
                "cmd.exe",
                new[] { "/d", "/c", "call", modCmd, "build", $"--config={configPath}" },
                workingDirectory: destination);
            if (!DryRun && Directory.Exists(modsRoot))
            {
                throw new BuildException(
                    $"template mod build check wrote to ModsRoot '{modsRoot}'; deploy must stay opt-in.");
            }

            InvokeTool(
                "template mod deploy check",
                "cmd.exe",
                new[] { "/d", "/c", "call", modCmd, "deploy", $"--config={configPath}" },
                workingDirectory: destination);
            if (DryRun)
            {
                return;
            }

            foreach (string relative in new[]
            {
                "modid.mod",
                "modid\\descriptor.mod",
                "modid\\localisation\\Foo.csv",
                "modid\\ck2se\\net\\Foo.dll",
                "modid\\ck2se\\net\\Foo.deps.json",
                "modid\\ck2se\\net\\mod.json",
            })
            {
                string path = Path.Combine(modsRoot, relative);
                if (!File.Exists(path))
                {
                    throw new BuildException(
                        $"template mod deploy check did not copy the mod payload into the redirected ModsRoot '{modsRoot}' (missing '{relative}').");
                }
            }

            string deployedUi = Path.Combine(modsRoot, "modid", "ui");
            if (Directory.Exists(deployedUi))
            {
                throw new BuildException(
                    $"template mod deploy check created a 'ui' folder in '{modsRoot}\\modid' for a project with no ui files.");
            }

            // Web UI assets: a project ui\ folder deploys under <ModsRoot>\<ModId>\ui\
            // preserving subfolders, and a redeploy replaces the earlier ui tree.
            string sourceUi = Path.Combine(destination, "ui");
            Directory.CreateDirectory(Path.Combine(sourceUi, "hud"));
            File.WriteAllText(Path.Combine(sourceUi, "index.html"), "<!DOCTYPE html>\n", new UTF8Encoding(false));
            File.WriteAllText(Path.Combine(sourceUi, "hud", "topbar.html"), "<p>topbar</p>\n", new UTF8Encoding(false));
            Directory.CreateDirectory(deployedUi);
            File.WriteAllText(Path.Combine(deployedUi, "stale.txt"), "stale\n", new UTF8Encoding(false));

            InvokeTool(
                "template mod ui deploy check",
                "cmd.exe",
                new[] { "/d", "/c", "call", modCmd, "deploy", $"--config={configPath}" },
                workingDirectory: destination);

            foreach (string relative in new[]
            {
                "modid\\ui\\index.html",
                "modid\\ui\\hud\\topbar.html",
            })
            {
                string path = Path.Combine(modsRoot, relative);
                if (!File.Exists(path))
                {
                    throw new BuildException(
                        $"template mod ui deploy check did not copy the ui asset into the redirected ModsRoot '{modsRoot}' (missing '{relative}').");
                }
            }

            if (File.Exists(Path.Combine(deployedUi, "stale.txt")))
            {
                throw new BuildException(
                    $"template mod ui deploy check left a stale ui file in '{deployedUi}'; deploy must replace the mod folder.");
            }

            // A stale config apiDir/modsRoot must lose to CK2SE_DIR/CK2SE_MODS_ROOT; deploy
            // prints and writes the same CK2SE_MODS_ROOT target MSBuild resolves.
            ModBuildConfigRules.Save(staleConfigPath, new ModBuildConfig
            {
                ModId = "modid",
                Ck2seDir = RepoRoot,
                ApiDir = Path.Combine(templateCheck, "missing api"),
                ModsRoot = staleModsRoot,
                Dotnet = Toolchain.DotnetExe,
            });
            Environment.SetEnvironmentVariable("CK2SE_DIR", Toolchain.ManagedDir);
            Environment.SetEnvironmentVariable("CK2SE_MODS_ROOT", envModsRoot);
            InvokeTool(
                "template mod precedence check",
                "cmd.exe",
                new[] { "/d", "/c", "call", modCmd, "deploy", $"--config={staleConfigPath}" },
                workingDirectory: destination);
            if (!LastOutputText.Contains(envModsRoot, StringComparison.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"template mod precedence check did not print the CK2SE_MODS_ROOT target '{envModsRoot}': {LastOutputText.Trim()}");
            }

            foreach (string relative in new[]
            {
                "modid.mod",
                "modid\\descriptor.mod",
                "modid\\localisation\\Foo.csv",
                "modid\\ck2se\\net\\Foo.dll",
                "modid\\ck2se\\net\\Foo.deps.json",
                "modid\\ck2se\\net\\mod.json",
                "modid\\ui\\index.html",
                "modid\\ui\\hud\\topbar.html",
            })
            {
                string path = Path.Combine(envModsRoot, relative);
                if (!File.Exists(path))
                {
                    throw new BuildException(
                        $"template mod precedence check did not copy the mod payload into CK2SE_MODS_ROOT '{envModsRoot}' (missing '{relative}').");
                }
            }

            if (Directory.Exists(staleModsRoot))
            {
                throw new BuildException(
                    $"template mod precedence check deployed into the stale config ModsRoot '{staleModsRoot}' instead of CK2SE_MODS_ROOT.");
            }

            SaveStamp("template-check", fingerprint);
        }
        finally
        {
            Environment.SetEnvironmentVariable("CK2SE_DIR", savedCk2seDir);
            Environment.SetEnvironmentVariable("CK2SE_MODS_ROOT", savedModsRoot);
        }
    }

    private void InvokePluginTemplateBuild()
    {
        string templateDir = PathOf("ck2se", "templates", "ck2plugin");
        if (!Directory.Exists(templateDir))
        {
            throw new BuildException($"plugin template not found at '{templateDir}'.");
        }

        string templateCheck = PathOf("build", "template-check");
        string destination = Path.Combine(templateCheck, "FooPlugin");
        string modsRoot = Path.Combine(templateCheck, "plugin's & R&D mods");
        string configPath = Path.Combine(templateCheck, "FooPlugin.build.json");
        string? savedIncludeDir = Environment.GetEnvironmentVariable("CK2SE_INCLUDE_DIR");
        string? savedVsRoot = Environment.GetEnvironmentVariable("CK2SE_VS_ROOT");
        string? savedModsRoot = Environment.GetEnvironmentVariable("CK2SE_MODS_ROOT");
        string? savedInstallDir = Environment.GetEnvironmentVariable("CK2SE_INSTALL_DIR");
        string fingerprint = ComputeTreeFingerprint(
            new[] { "ck2se/templates/ck2plugin", "ck2se/include", "tools/Ck2se/Build" },
            null,
            new[] { "Directory.Build.props", "global.json", "VERSION" },
            "vs=" + Toolchain.VsInstall);
        string[] stampOutputs =
        {
            Path.Combine(destination, "build", "Foo.dll"),
            Path.Combine(modsRoot, "modid.mod"),
            Path.Combine(modsRoot, "modid", "ck2se", "plugins", "Foo.dll"),
            Path.Combine(modsRoot, "modid", "ck2se", "plugins", "Foo.json"),
        };
        if (!DryRun && TryUseStamp("plugin-template-check", fingerprint, stampOutputs))
        {
            WriteLine("[build] plugin template build check up to date; skipping");
            return;
        }

        if (DryRun)
        {
            WriteLine("[build] dry-run: copy ck2se\\templates\\ck2plugin to build\\template-check\\FooPlugin, configure, build Foo.dll, check exports, deploy");
        }
        else
        {
            if (Directory.Exists(destination))
            {
                Directory.Delete(destination, true);
            }

            if (Directory.Exists(modsRoot))
            {
                Directory.Delete(modsRoot, true);
            }

            PluginRules.RenderTemplate(templateDir, destination, "Foo", "modid", "Foo");
            if (!File.Exists(Path.Combine(destination, ".gitignore")))
            {
                throw new BuildException("plugin template build check: the copied template has no .gitignore.");
            }

            File.WriteAllText(configPath, "{ this is not valid json\n", new UTF8Encoding(false));
        }

        try
        {
            Environment.SetEnvironmentVariable("CK2SE_INCLUDE_DIR", null);
            Environment.SetEnvironmentVariable("CK2SE_VS_ROOT", null);
            Environment.SetEnvironmentVariable("CK2SE_MODS_ROOT", null);
            Environment.SetEnvironmentVariable("CK2SE_INSTALL_DIR", null);

            string pluginCmd = Path.Combine(destination, "plugin.cmd");
            string dll = Path.Combine(destination, "build", "Foo.dll");

            InvokeTool(
                "plugin template configure check",
                "cmd.exe",
                new[]
                {
                    "/d", "/c", "call", pluginCmd, "configure", "--yes",
                    $"--ck2se={RepoRoot}",
                    $"--mods-root={modsRoot}",
                    $"--vs-root={Toolchain.VsInstall}",
                    $"--config={configPath}",
                },
                workingDirectory: destination);
            if (!DryRun)
            {
                PluginBuildConfig written = PluginBuildConfigRules.Load(configPath);
                string expectedInclude = Path.Combine(RepoRoot, "ck2se", "include");
                if (!string.Equals(written.PluginId, "modid", StringComparison.Ordinal) ||
                    !string.Equals(written.IncludeDir, expectedInclude, StringComparison.OrdinalIgnoreCase) ||
                    !string.Equals(written.ModsRoot, modsRoot, StringComparison.OrdinalIgnoreCase) ||
                    !string.Equals(written.VsRoot, Toolchain.VsInstall, StringComparison.OrdinalIgnoreCase))
                {
                    throw new BuildException(
                        $"plugin template configure check wrote unexpected values to '{configPath}' " +
                        $"(pluginId '{written.PluginId}', includeDir '{written.IncludeDir}', modsRoot '{written.ModsRoot}', vsRoot '{written.VsRoot}').");
                }
            }

            InvokeTool(
                "plugin template build check",
                "cmd.exe",
                new[] { "/d", "/c", "call", pluginCmd, "build", $"--config={configPath}" },
                workingDirectory: destination);
            if (!DryRun)
            {
                if (!File.Exists(dll))
                {
                    throw new BuildException($"plugin template build check did not produce '{dll}'.");
                }

                if (Directory.Exists(modsRoot))
                {
                    throw new BuildException(
                        $"plugin template build check wrote to ModsRoot '{modsRoot}'; build must not deploy.");
                }
            }

            string dumpbin = DryRun ? "dumpbin.exe" : PluginRules.FindDumpbin(Toolchain.VsInstall);
            InvokeTool(
                "plugin template exports check",
                dumpbin,
                new[] { "/nologo", "/exports", dll },
                workingDirectory: destination);
            if (!DryRun)
            {
                PluginRules.AssertPluginExports(LastOutputText, dll);
            }

            if (!DryRun)
            {
                File.WriteAllText(Path.Combine(destination, "Foo.json"), "{ \"demo\": true }\n", new UTF8Encoding(false));
            }

            InvokeTool(
                "plugin template deploy check",
                "cmd.exe",
                new[] { "/d", "/c", "call", pluginCmd, "deploy", $"--config={configPath}" },
                workingDirectory: destination);
            if (DryRun)
            {
                return;
            }

            foreach (string file in PluginRules.ExpectedDeployedFiles(modsRoot, "modid", "Foo"))
            {
                if (!File.Exists(file))
                {
                    throw new BuildException(
                        $"plugin template deploy check did not copy '{file}' into the redirected ModsRoot '{modsRoot}'.");
                }
            }

            if (!File.Exists(Path.Combine(modsRoot, "modid", "ck2se", "plugins", "Foo.json")))
            {
                throw new BuildException(
                    $"plugin template deploy check did not copy the optional Foo.json into the plugin folder under '{modsRoot}'.");
            }

            string launcher = File.ReadAllText(Path.Combine(modsRoot, "modid.mod"));
            if (!launcher.Contains("path = \"mod/modid\"", StringComparison.Ordinal) ||
                !launcher.Contains("name = \"Foo\"", StringComparison.Ordinal))
            {
                throw new BuildException($"plugin template deploy check wrote an unexpected launcher descriptor:\n{launcher}");
            }

            string descriptor = File.ReadAllText(Path.Combine(modsRoot, "modid", "descriptor.mod"));
            if (!descriptor.Contains("supported_version = \"3.3.*\"", StringComparison.Ordinal) ||
                !descriptor.Contains("name = \"Foo\"", StringComparison.Ordinal))
            {
                throw new BuildException($"plugin template deploy check wrote an unexpected descriptor.mod:\n{descriptor}");
            }

            SaveStamp("plugin-template-check", fingerprint);
        }
        finally
        {
            Environment.SetEnvironmentVariable("CK2SE_INCLUDE_DIR", savedIncludeDir);
            Environment.SetEnvironmentVariable("CK2SE_VS_ROOT", savedVsRoot);
            Environment.SetEnvironmentVariable("CK2SE_MODS_ROOT", savedModsRoot);
            Environment.SetEnvironmentVariable("CK2SE_INSTALL_DIR", savedInstallDir);
        }
    }

    private void InvokeSampleBuild()
    {
        // Surface and CompatHarness share Ck2Net.Api and CK2NET.Host project references,
        // and HearthlightTests references Hearthlight; build the shared projects and
        // restore the roots once before the parallel pass, which uses --no-dependencies,
        // so two dotnet builds never write the same project output at once.
        string surface = PathOf("ck2net", "Surface", "Ck2Net.Surface.csproj");
        string hearthlightTests = PathOf("samples", "HearthlightTests", "HearthlightTests.csproj");
        string compatHarness = PathOf("ck2net", "test", "compat", "CompatHarness", "CompatHarness.csproj");
        var sharedBuilds = new (string Label, string Project)[]
        {
            ("dotnet build ck2net api", PathOf("ck2net", "Api", "Ck2Net.Api.csproj")),
            ("dotnet build ck2net host", PathOf("ck2net", "Host", "Managed", "CK2NET.Host.csproj")),
            ("dotnet build CompatHarness legacy mod", PathOf("ck2net", "test", "compat", "LegacyV1", "LegacyV1.csproj")),
            ("dotnet build Hearthlight sample", PathOf("samples", "Hearthlight", "Hearthlight.csproj")),
            ("dotnet build ck2net_verify sample", PathOf("samples", "ck2net_verify", "ck2net_verify.csproj")),
        };
        var builds = new (string Label, string[] Args)[]
        {
            ("dotnet build Ck2Net.Surface",
                new[] { "build", surface, "-c", Toolchain.DotnetConfig, "--nologo", "--no-dependencies", "--no-restore" }),
            ("dotnet build HearthlightTests",
                new[] { "build", hearthlightTests, "-c", Toolchain.DotnetConfig, "--nologo", "--no-dependencies", "--no-restore" }),
            ("dotnet build CompatHarness",
                new[] { "build", compatHarness, "-c", Toolchain.DotnetConfig, "--nologo", "--no-dependencies", "--no-restore" }),
        };
        if (DryRun)
        {
            foreach ((string label, string project) in sharedBuilds)
            {
                InvokeTool(label, Toolchain.DotnetExe, new[] { "build", project, "-c", Toolchain.DotnetConfig, "--nologo" });
            }

            foreach (string project in new[] { surface, hearthlightTests, compatHarness })
            {
                InvokeTool("dotnet restore " + Path.GetFileNameWithoutExtension(project), Toolchain.DotnetExe,
                    new[] { "restore", project });
            }

            foreach ((string label, string[] arguments) in builds)
            {
                InvokeTool(label, Toolchain.DotnetExe, arguments);
            }

            return;
        }

        string fingerprint = ComputeTreeFingerprint(
            new[]
            {
                "ck2net/Surface", "ck2net/Api", "samples/Hearthlight", "samples/HearthlightTests",
                "samples/ck2net_verify", "ck2net/test/compat", "ck2net/Host/Managed",
            },
            null,
            new[] { "Directory.Build.props", "global.json", "VERSION" },
            "dotnet=" + Toolchain.DotnetVersion + ";config=" + Toolchain.DotnetConfig);
        string[] outputs =
        {
            Toolchain.SurfaceDll,
            Toolchain.HearthlightTestsDll,
            PathOf("ck2net", "test", "compat", "CompatHarness", "bin", Toolchain.DotnetConfig, "net10.0", "CompatHarness.dll"),
            PathOf("ck2net", "test", "compat", "CompatHarness", "bin", Toolchain.DotnetConfig, "net10.0", "mods", "legacy", "LegacyV1.dll"),
            PathOf("samples", "Hearthlight", "bin", Toolchain.DotnetConfig, "net10.0", "Hearthlight.dll"),
            PathOf("samples", "Hearthlight", "bin", Toolchain.DotnetConfig, "net10.0", "Hearthlight.deps.json"),
            PathOf("samples", "ck2net_verify", "bin", Toolchain.DotnetConfig, "net10.0", "ck2net_verify.dll"),
            PathOf("samples", "ck2net_verify", "bin", Toolchain.DotnetConfig, "net10.0", "ck2net_verify.deps.json"),
        };
        if (TryUseStamp("samples", fingerprint, outputs))
        {
            WriteLine("[build] sample projects up to date; skipping dotnet build");
        }
        else
        {
            foreach ((string label, string project) in sharedBuilds)
            {
                (int code, string output) = RunCapturedTool(
                    Toolchain.DotnetExe,
                    new[] { "build", project, "-c", Toolchain.DotnetConfig, "--nologo" },
                    RepoRoot);
                PrintCapturedTool(label, code, output);
            }

            foreach (string project in new[] { surface, hearthlightTests, compatHarness })
            {
                (int code, string output) = RunCapturedTool(
                    Toolchain.DotnetExe,
                    new[] { "restore", project },
                    RepoRoot);
                PrintCapturedTool("dotnet restore " + Path.GetFileNameWithoutExtension(project), code, output);
            }

            Task<(int Code, string Output)>[] tasks = builds
                .Select(build => Task.Run(() => RunCapturedTool(Toolchain.DotnetExe, build.Args, RepoRoot)))
                .ToArray();
            Task.WaitAll(tasks);
            for (int i = 0; i < builds.Length; i++)
            {
                PrintCapturedTool(builds[i].Label, tasks[i].Result.Code, tasks[i].Result.Output);
            }

            SaveStamp("samples", fingerprint);
        }

        foreach ((string folder, string csv, string assembly) in new[]
                 {
                     ("Hearthlight", "hearthlight.csv", "Hearthlight"),
                     ("ck2net_verify", "ck2net_verify.csv", "ck2net_verify"),
                 })
        {
            string localisation = PathOf("samples", folder, "localisation");
            string[] csvs = Directory.Exists(localisation)
                ? Directory.GetFiles(localisation, "*.csv", SearchOption.TopDirectoryOnly)
                : Array.Empty<string>();
            if (csvs.Length != 1 ||
                !string.Equals(Path.GetFileName(csvs[0]), csv, StringComparison.OrdinalIgnoreCase))
            {
                throw new BuildException(
                    $"samples\\{folder}\\localisation must hold only {csv}; update the sample build and its documentation together.");
            }

            string sampleOut = PathOf("samples", folder, "bin", Toolchain.DotnetConfig, "net10.0");
            foreach (string file in new[] { assembly + ".dll", assembly + ".deps.json" })
            {
                string path = Path.Combine(sampleOut, file);
                if (!File.Exists(path))
                {
                    throw new BuildException($"expected sample build output '{path}' is missing.");
                }
            }
        }
    }

    // Builds the bundled CK2 Options mod and stages its mod folder in the build tree, where
    // dist staging and `ck2se start` pick it up: build\bin\<Config>\mods\ck2options\.
    private void InvokeBundledModBuild()
    {
        string project = PathOf("ck2options", "ck2options.csproj");
        string testsProject = PathOf("ck2options", "tests", "ck2options.Tests.csproj");
        string modRoot = PathOf("build", "bin", Config, "mods", "ck2options");
        string netDir = Path.Combine(modRoot, "ck2se", "net");
        string managedDir = Toolchain.ManagedDir;
        if (DryRun)
        {
            InvokeTool("dotnet build ck2options",
                Toolchain.DotnetExe,
                new[] { "build", project, "-c", Toolchain.DotnetConfig, "--nologo", $"-p:Ck2NetApiDir={managedDir}" });
            InvokeTool("dotnet build Ck2OptionsTests",
                Toolchain.DotnetExe,
                new[] { "build", testsProject, "-c", Toolchain.DotnetConfig, "--nologo", $"-p:Ck2NetApiDir={managedDir}" });
            WriteLine("[build] dry-run: stage the bundled ck2options mod folder in build\\bin\\<Config>\\mods\\ck2options");
            return;
        }

        string fingerprint = ComputeTreeFingerprint(
            new[] { "ck2options/Keybindings", "ck2options/presets", "ck2options/tests" },
            new[] { ".cs", ".csproj", ".json" },
            new[] { "ck2options/ck2options.cs", "ck2options/ck2options.csproj", "ck2options/mod.json" },
            "dotnet=" + Toolchain.DotnetVersion + ";config=" + Toolchain.DotnetConfig);
        string[] outputs =
        {
            PathOf("ck2options", "bin", Toolchain.DotnetConfig, "net10.0", "ck2options.dll"),
            PathOf("ck2options", "bin", Toolchain.DotnetConfig, "net10.0", "ck2options.deps.json"),
            Toolchain.OptionsTestsDll,
            Path.Combine(netDir, "ck2options.dll"),
            Path.Combine(netDir, "ck2options.deps.json"),
            Path.Combine(netDir, "mod.json"),
            Path.Combine(modRoot, "presets", "traditional.json"),
            Path.Combine(modRoot, "presets", "ck3-wasd.json"),
            Path.Combine(modRoot, "presets", "labels.json"),
        };
        if (TryUseStamp("ck2options-" + Config, fingerprint, outputs))
        {
            WriteLine("[build] ck2options mod up to date; skipping dotnet build");
            return;
        }

        var builds = new (string Label, string[] Args)[]
        {
            ("dotnet build ck2options",
                new[] { "build", project, "-c", Toolchain.DotnetConfig, "--nologo", $"-p:Ck2NetApiDir={managedDir}" }),
            ("dotnet build Ck2OptionsTests",
                new[] { "build", testsProject, "-c", Toolchain.DotnetConfig, "--nologo", $"-p:Ck2NetApiDir={managedDir}" }),
        };
        foreach ((string label, string[] arguments) in builds)
        {
            (int code, string output) = RunCapturedTool(Toolchain.DotnetExe, arguments, RepoRoot);
            PrintCapturedTool(label, code, output);
        }

        string modOutput = PathOf("ck2options", "bin", Toolchain.DotnetConfig, "net10.0");
        string[] modFiles =
        {
            "ck2options.dll", "ck2options.deps.json", "ck2options.runtimeconfig.json",
        };
        if (Directory.Exists(netDir))
        {
            Directory.Delete(netDir, true);
        }

        Directory.CreateDirectory(netDir);
        foreach (string name in modFiles)
        {
            string source = Path.Combine(modOutput, name);
            if (!File.Exists(source))
            {
                throw new BuildException($"expected ck2options build output '{source}' is missing.");
            }

            File.Copy(source, Path.Combine(netDir, name), true);
        }

        File.Copy(PathOf("ck2options", "mod.json"), Path.Combine(netDir, "mod.json"), true);

        string presetsSource = PathOf("ck2options", "presets");
        string presetsTarget = Path.Combine(modRoot, "presets");
        if (Directory.Exists(presetsTarget))
        {
            Directory.Delete(presetsTarget, true);
        }

        Directory.CreateDirectory(presetsTarget);
        foreach (string file in Directory.GetFiles(presetsSource, "*.json"))
        {
            File.Copy(file, Path.Combine(presetsTarget, Path.GetFileName(file)), true);
        }

        // The web UI is a committed build output (web/ -> ui/); the mod folder serves ui/ as-is.
        string uiSource = PathOf("ck2options", "ui");
        string uiTarget = Path.Combine(modRoot, "ui");
        if (!Directory.Exists(uiSource) || !File.Exists(Path.Combine(uiSource, "index.html")))
        {
            throw new BuildException(
                $"ck2options web UI is missing at '{uiSource}' (index.html not found); build it from ck2options/web with 'npm run verify'.");
        }

        if (Directory.Exists(uiTarget))
        {
            Directory.Delete(uiTarget, true);
        }

        CopyTree(uiSource, uiTarget);
        SaveStamp("ck2options-" + Config, fingerprint);
    }

    private void InvokeStageDist()
    {
        string dist = PathOf("dist");
        IReadOnlyList<DistEntry> layout = DistLayout.Build(RepoRoot, Config);
        LayoutRules.AssertShippablePaths(layout.Select(entry => entry.Path), "stage dist");
        if (DryRun)
        {
            WriteLine($"[build] dry-run: stage dist\\ ({layout.Count} files)");
            foreach (DistEntry entry in layout)
            {
                WriteLine($"[build] dry-run:   dist\\{entry.Path.Replace('/', '\\')}");
            }

            return;
        }

        if (File.Exists(dist))
        {
            File.Delete(dist);
        }

        Directory.CreateDirectory(dist);
        var layoutPaths = new HashSet<string>(
            layout.Select(entry => entry.Path.Replace('\\', '/')),
            StringComparer.OrdinalIgnoreCase);
        foreach (string existing in Directory.EnumerateFiles(dist, "*", SearchOption.AllDirectories))
        {
            string relative = Path.GetRelativePath(dist, existing).Replace('\\', '/');
            if (!layoutPaths.Contains(relative))
            {
                SyncDeleteIfUnlocked(existing, dist);
            }
        }

        var layoutDirs = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (DistEntry entry in layout)
        {
            string? dir = Path.GetDirectoryName(entry.Path.Replace('/', '\\'));
            while (!string.IsNullOrEmpty(dir))
            {
                layoutDirs.Add(dir.Replace('\\', '/'));
                dir = Path.GetDirectoryName(dir);
            }
        }

        foreach (string existingDir in Directory.EnumerateDirectories(dist, "*", SearchOption.AllDirectories)
                     .OrderByDescending(path => path.Length))
        {
            string relative = Path.GetRelativePath(dist, existingDir).Replace('\\', '/');
            if (layoutDirs.Contains(relative) ||
                Directory.EnumerateFileSystemEntries(existingDir).Any())
            {
                continue;
            }

            try
            {
                Directory.Delete(existingDir, false);
            }
            catch (Exception ex) when (ex is IOException || ex is UnauthorizedAccessException)
            {
                string processes = DescribeProcessesUsing(dist);
                string owner = processes.Length > 0 ? $" (process: {processes})" : "";
                throw new BuildException(
                    $"dist staging: stale directory dist\\{relative.Replace('/', '\\')} is locked{owner}; close the program using dist\\ and rerun: {ex.Message}");
            }
        }

        int copied = 0;
        foreach (DistEntry entry in layout)
        {
            string relative = entry.Path.Replace('\\', '/');
            if (!File.Exists(entry.Source))
            {
                throw new BuildException(
                    $"dist staging: missing source '{entry.Source}' for dist\\{entry.Path.Replace('/', '\\')}. Run a clean build; a build output or tracked " +
                    "input the layout names is absent.");
            }

            string target = Path.Combine(dist, entry.Path.Replace('/', '\\'));
            string? parent = Path.GetDirectoryName(target);
            if (!string.IsNullOrEmpty(parent))
            {
                Directory.CreateDirectory(parent);
            }

            FileInfo from = new(entry.Source);
            FileInfo to = new(target);
            if (to.Exists && to.Length == from.Length && to.LastWriteTimeUtc == from.LastWriteTimeUtc)
            {
                continue;
            }

            try
            {
                File.Copy(entry.Source, target, true);
                copied += 1;
            }
            catch (Exception ex) when (ex is IOException || ex is UnauthorizedAccessException)
            {
                string processes = DescribeProcessesUsing(dist);
                string owner = processes.Length > 0 ? $" (process: {processes})" : "";
                throw new BuildException(
                    $"dist staging: dist\\{entry.Path.Replace('/', '\\')} is locked{owner}; close the program using dist\\ and rerun: {ex.Message}");
            }
        }

        WriteLine($"[build] staged {layout.Count} file(s) under {dist} ({copied} updated)");
    }

    private static string DescribeProcessesUsing(string directory)
    {
        var names = new List<string>();
        string prefix = Path.GetFullPath(directory).TrimEnd('\\', '/') + Path.DirectorySeparatorChar;
        foreach (Process process in Process.GetProcesses())
        {
            try
            {
                string? file = process.MainModule?.FileName;
                if (!string.IsNullOrEmpty(file) &&
                    file.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
                {
                    names.Add($"{process.ProcessName}.exe (pid {process.Id})");
                }
            }
            catch (Exception)
            {
            }
            finally
            {
                process.Dispose();
            }
        }

        return string.Join(", ", names.Distinct(StringComparer.OrdinalIgnoreCase));
    }

    public void CMakeConfigureVerb()
    {
        InitializeToolchain();
        InvokeStep("cmake-configure (CMake preset default)", InvokeCMakeConfigure);
    }

    public void BuildStage()
    {
        InitializeToolchain();
        InvokeStep("tools and generator gates", () =>
        {
            InvokeToolProjects();
            InvokeGeneratorGates();
            InvokeTooltipPlacementGate();
        });
        InvokeStep("native CMake build", InvokeNativeBuild);
        InvokeStep("ck2net managed and fixture build", () => InvokeHostBuild(false));
        InvokeStep("stage build tree runtime", InvokeStageStartRuntime);
        InvokeStep("surface and sample tests build", InvokeSampleBuild);
        InvokeStep("bundled ck2options mod build", InvokeBundledModBuild);
        InvokeStep("template build check", InvokeTemplateBuild);
        InvokeStep("plugin template build check", InvokePluginTemplateBuild);
        InvokeStep("stage dist", InvokeStageDist);
    }
}
