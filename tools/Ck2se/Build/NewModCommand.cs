using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private static void RunDotnetChecked(string dotnetExe, IReadOnlyList<string> arguments)
    {
        int code = RunProcessDirect(dotnetExe, arguments);
        if (code != 0)
        {
            throw new BuildException($"dotnet {string.Join(" ", arguments)} failed with exit code {code}.");
        }
    }

    private static int RunProcessDirect(string filePath, IReadOnlyList<string> arguments)
    {
        var startInfo = new System.Diagnostics.ProcessStartInfo
        {
            FileName = filePath,
            UseShellExecute = false,
        };
        foreach (string argument in arguments)
        {
            startInfo.ArgumentList.Add(argument);
        }

        using var process = new System.Diagnostics.Process { StartInfo = startInfo };
        process.Start();
        process.WaitForExit();
        return process.ExitCode;
    }

    private string ResolveNewModApiDir(out bool wouldBuildHost)
    {
        wouldBuildHost = false;
        if (!string.IsNullOrEmpty(Options.ApiDir))
        {
            string explicitDir = NewModRules.ResolvePath(Options.ApiDir);
            if (!File.Exists(Path.Combine(explicitDir, "Ck2Net.Api.dll")))
            {
                throw new BuildException($"Ck2Net.Api.dll was not found in '{explicitDir}' (--api-dir).");
            }

            return explicitDir;
        }

        string[] candidates =
        {
            PathOf("build", "bin", "Release", "ck2net", "managed"),
            PathOf("build", "bin", "Debug", "ck2net", "managed"),
        };
        foreach (string candidate in candidates)
        {
            if (File.Exists(Path.Combine(candidate, "Ck2Net.Api.dll")))
            {
                return candidate;
            }
        }

        WriteLine("[new-mod] Ck2Net.Api.dll was not found under build\\bin\\<Config>\\ck2net\\managed; building the CK2NET host");
        wouldBuildHost = true;
        if (DryRun)
        {
            return "";
        }

        InitializeToolchain();
        HostBuild(clean: false, run: false);
        foreach (string candidate in candidates)
        {
            if (File.Exists(Path.Combine(candidate, "Ck2Net.Api.dll")))
            {
                return candidate;
            }
        }

        throw new BuildException("the CK2NET host build finished but Ck2Net.Api.dll was not found under build\\bin\\<Config>\\ck2net\\managed.");
    }

    public void NewModVerb()
    {
        string templateDir = PathOf("ck2net", "templates", "ck2net");
        if (!Directory.Exists(templateDir))
        {
            throw new BuildException($"template not found at '{templateDir}'.");
        }

        string outDir = NewModRules.ResolvePath(Options.Path);
        string folderName = NewModRules.DefaultNameFromPath(outDir);
        string name = string.IsNullOrEmpty(Options.Name) ? folderName : Options.Name;
        string id = string.IsNullOrEmpty(Options.Id) ? NewModRules.DefaultIdFromPath(outDir) : Options.Id;
        NewModRules.ValidateName(name);
        NewModRules.ValidateId(id);
        string projectName = id;
        string codeName = NewModRules.ProjectName(name);

        string dotnetExe = "";
        if (!DryRun)
        {
            dotnetExe = ToolchainDiscovery.FindDotnetExe(Options.Dotnet);
        }

        string apiDir = ResolveNewModApiDir(out bool wouldBuildHost);
        string modsRoot = NewModRules.ResolveModsRoot(
            Options.ModsRoot,
            Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments));
        if (File.Exists(outDir))
        {
            throw new BuildException($"output path '{outDir}' is a file, not a project folder. Pass a folder for the project folder.");
        }

        if (NewModRules.HasOutputConflict(outDir, Options.Force))
        {
            throw new BuildException($"output folder '{outDir}' already exists and is not empty. Pass --force to overwrite the template files in it.");
        }

        string configPath = ModBuildConfigRules.ResolvePath(id);
        string configDisplay = apiDir.Length == 0 ? "(built by the CK2NET host build)" : apiDir;

        WriteLine($"[new-mod] template: {templateDir}");
        WriteLine($"[new-mod] project:  {outDir}");
        WriteLine($"[new-mod] name:     {name}");
        WriteLine($"[new-mod] id:       {id}");
        WriteLine($"[new-mod] Api:      {configDisplay}");
        if (modsRoot.Length > 0)
        {
            WriteLine($"[new-mod] ModsRoot: {modsRoot}");
        }

        WriteLine($"[new-mod] Config:   {configPath}");
        if (DryRun)
        {
            WriteLine($"[build] dry-run new-mod: project {Path.Combine(outDir, projectName + ".csproj")} (mod id {id})");
            if (wouldBuildHost)
            {
                WriteLine("[build] dry-run new-mod: would build the CK2NET host first (ck2se host)");
            }

            WriteLine($"[build] dry-run new-mod: dotnet new install {templateDir} --force");
            WriteLine($"[build] dry-run new-mod: dotnet {string.Join(" ", NewModRules.DotnetNewArgs(projectName, codeName, name, id, outDir, Options.Force))}");
            WriteLine($"[build] dry-run new-mod: dotnet new uninstall {templateDir}");
            WriteLine($"[build] dry-run new-mod: write mod build config {configPath}");
            WriteLine($"[build] dry-run new-mod: dotnet {string.Join(" ", NewModRules.DotnetBuildArgs(Path.Combine(outDir, projectName + ".csproj"), apiDir, modsRoot, Options.Deploy))}");
            WriteLine("[build] dry-run new-mod: writes nothing");
            return;
        }

        if (Options.Force)
        {
            NewModRules.ClearOutputDirectory(outDir);
        }

        RunDotnetChecked(dotnetExe, new[] { "new", "install", templateDir, "--force" });
        try
        {
            RunDotnetChecked(dotnetExe, NewModRules.DotnetNewArgs(projectName, codeName, name, id, outDir, Options.Force));
        }
        finally
        {
            _ = ToolchainDiscovery.RunCaptureMerged(dotnetExe, new[] { "new", "uninstall", templateDir });
        }

        string project = Path.Combine(outDir, projectName + ".csproj");
        if (!File.Exists(project))
        {
            throw new BuildException($"the template did not create '{project}'.");
        }

        ModBuildConfigRules.Save(configPath, new ModBuildConfig
        {
            ModId = id,
            Ck2seDir = RepoRoot,
            ApiDir = apiDir,
            ModsRoot = modsRoot,
            Dotnet = dotnetExe,
        });

        RunDotnetChecked(dotnetExe, NewModRules.DotnetBuildArgs(project, apiDir, modsRoot, Options.Deploy));

        WriteLine($"[new-mod] created {project} (mod id {id})");
        WriteLine($"[new-mod] built   {Path.Combine(outDir, "bin", "Release", "net10.0", projectName + ".dll")}");
        WriteLine($"[new-mod] config  {configPath}");

        if (Options.Deploy)
        {
            if (modsRoot.Length == 0)
            {
                throw new BuildException("could not resolve a ModsRoot folder for the deploy; pass --mods-root <folder>.");
            }

            string[] expected = NewModRules.ExpectedDeployedFiles(modsRoot, id, projectName);
            foreach (string file in expected)
            {
                if (!File.Exists(file))
                {
                    throw new BuildException($"deploy check: expected deployed file '{file}' is missing.");
                }
            }

            WriteLine($"[new-mod] deployed to {modsRoot}");
            foreach (string file in expected)
            {
                WriteLine($"[new-mod]   {file}");
            }

            WriteLine($"[new-mod] enable mod '{id}': tick it in the CK2 launcher's Mods tab (the game mounts its localisation),");
            WriteLine($"[new-mod]   then start CK2SE.exe with -mod {id} (bare mod name, last on the command line)");
            WriteLine("[new-mod] CK2NET is a core plugin beside CK2SE.dll; there is no separate ck2net mod to enable");
        }
        else
        {
            WriteLine($"[new-mod] build again or deploy from the project: {Path.Combine(outDir, "mod.cmd")} build | deploy | configure");
            WriteLine($"[new-mod] plain dotnet build reads the same config; deploy stays opt-in: dotnet build \"{project}\" -c Release -p:DeployMod=true");
            if (modsRoot.Length > 0)
            {
                WriteLine($"[new-mod] ModsRoot: {modsRoot} (change with mod.cmd configure or -p:ModsRoot=<folder>)");
            }
        }
    }
}
