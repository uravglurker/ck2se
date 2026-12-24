using System;
using System.IO;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    private static string ResolvePluginIncludeDir(string ck2seDir, string includeDirOption, string repoRoot)
    {
        if (!string.IsNullOrWhiteSpace(includeDirOption))
        {
            string dir = NewModRules.ResolvePath(includeDirOption);
            if (!PluginRules.HasHeaders(dir))
            {
                throw new BuildException(
                    $"ck2se_plugin_api.h and ck2se_hook.h were not found in '{dir}' (--include-dir).");
            }

            return dir;
        }

        string baseDir = string.IsNullOrWhiteSpace(ck2seDir) ? repoRoot : NewModRules.ResolvePath(ck2seDir);
        if (!Directory.Exists(baseDir))
        {
            throw new BuildException($"the CK2SE folder '{baseDir}' does not exist (--ck2se).");
        }

        string[] candidates =
        {
            Path.Combine(baseDir, "ck2se", "include"),
            Path.Combine(baseDir, "include"),
        };
        foreach (string candidate in candidates)
        {
            if (PluginRules.HasHeaders(candidate))
            {
                return candidate;
            }
        }

        throw new BuildException(
            $"ck2se_plugin_api.h and ck2se_hook.h were not found under '{baseDir}' (looked in ck2se\\include and include). " +
            "Pass --ck2se <CK2SE checkout or install folder> or --include-dir <folder holding the headers>.");
    }

    public void NewPluginVerb()
    {
        string templateDir = PathOf("ck2se", "templates", "ck2plugin");
        if (!Directory.Exists(templateDir))
        {
            throw new BuildException($"plugin template not found at '{templateDir}'.");
        }

        string outDir = NewModRules.ResolvePath(Options.Path);
        string folderName = PluginRules.DefaultNameFromPath(outDir);
        string name = string.IsNullOrEmpty(Options.Name) ? folderName : Options.Name;
        string id = string.IsNullOrEmpty(Options.Id) ? PluginRules.DefaultIdFromPath(outDir) : Options.Id;
        PluginRules.ValidateName(name);
        PluginRules.ValidateId(id);
        string projectName = id;

        if (File.Exists(outDir))
        {
            throw new BuildException($"output path '{outDir}' is a file, not a project folder. Pass a folder for the project folder.");
        }

        if (NewModRules.HasOutputConflict(outDir, Options.Force))
        {
            throw new BuildException(
                $"output folder '{outDir}' already exists and is not empty. Pass --force to overwrite the template files in it.");
        }

        string ck2seDir = string.IsNullOrWhiteSpace(Options.Ck2seDir)
            ? RepoRoot
            : NewModRules.ResolvePath(Options.Ck2seDir);
        if (!string.IsNullOrWhiteSpace(Options.IncludeDir) && string.IsNullOrWhiteSpace(Options.Ck2seDir))
        {
            ck2seDir = "";
        }

        string includeDir = ResolvePluginIncludeDir(ck2seDir, Options.IncludeDir, RepoRoot);
        string modsRoot = NewModRules.ResolveModsRoot(
            Options.ModsRoot,
            Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments));
        string configPath = PluginBuildConfigRules.ResolvePath(id);
        string vsRoot = DryRun ? "" : ToolchainDiscovery.FindVsInstall(Options.VsRoot);
        if (DryRun && !string.IsNullOrWhiteSpace(Options.VsRoot))
        {
            vsRoot = NewModRules.ResolvePath(Options.VsRoot);
        }

        string projectSource = Path.Combine(outDir, projectName + ".cpp");
        string dllPath = Path.Combine(outDir, "build", projectName + ".dll");

        WriteLine($"[new-plugin] template: {templateDir}");
        WriteLine($"[new-plugin] project:  {outDir}");
        WriteLine($"[new-plugin] name:     {name}");
        WriteLine($"[new-plugin] id:       {id}");
        WriteLine($"[new-plugin] headers:  {includeDir}");
        if (modsRoot.Length > 0)
        {
            WriteLine($"[new-plugin] ModsRoot: {modsRoot}");
        }

        if (vsRoot.Length > 0)
        {
            WriteLine($"[new-plugin] VS:       {vsRoot}");
        }

        WriteLine($"[new-plugin] Config:   {configPath}");
        if (DryRun)
        {
            WriteLine($"[build] dry-run new-plugin: scaffold plugin project {projectSource} (mod id {id})");
            WriteLine($"[build] dry-run new-plugin: write plugin build config {configPath}");
            WriteLine($"[build] dry-run new-plugin: run plugin.cmd build --config {configPath}");
            if (Options.Deploy)
            {
                WriteLine($"[build] dry-run new-plugin: run plugin.cmd deploy --config {configPath}");
            }

            WriteLine("[build] dry-run new-plugin: writes nothing");
            return;
        }

        if (Options.Force)
        {
            NewModRules.ClearOutputDirectory(outDir);
        }

        PluginRules.RenderTemplate(templateDir, outDir, projectName, id, name);
        if (!File.Exists(projectSource))
        {
            throw new BuildException($"the template did not create '{projectSource}'.");
        }

        PluginBuildConfigRules.Save(configPath, new PluginBuildConfig
        {
            PluginId = id,
            Ck2seDir = ck2seDir,
            IncludeDir = includeDir,
            ModsRoot = modsRoot,
            VsRoot = vsRoot,
        });

        string pluginCmd = Path.Combine(outDir, "plugin.cmd");
        string verb = Options.Deploy ? "deploy" : "build";
        InvokeTool(
            $"new-plugin {verb}",
            "cmd.exe",
            new[] { "/d", "/c", "call", pluginCmd, verb, $"--config={configPath}" },
            workingDirectory: outDir);

        if (!File.Exists(dllPath))
        {
            throw new BuildException($"the plugin build finished but '{dllPath}' is missing.");
        }

        WriteLine($"[new-plugin] created {projectSource} (plugin id {id})");
        WriteLine($"[new-plugin] built   {dllPath}");
        WriteLine($"[new-plugin] config  {configPath}");

        if (Options.Deploy)
        {
            if (modsRoot.Length == 0)
            {
                throw new BuildException("could not resolve a ModsRoot folder for the deploy; pass --mods-root <folder>.");
            }

            string[] expected = PluginRules.ExpectedDeployedFiles(modsRoot, id, projectName);
            foreach (string file in expected)
            {
                if (!File.Exists(file))
                {
                    throw new BuildException($"deploy check: expected deployed file '{file}' is missing.");
                }
            }

            WriteLine($"[new-plugin] deployed to {modsRoot}");
            foreach (string file in expected)
            {
                WriteLine($"[new-plugin]   {file}");
            }

            WriteLine($"[new-plugin] enable mod '{id}': tick it in the CK2 launcher's Mods tab,");
            WriteLine($"[new-plugin]   then start CK2SE.exe with -mod {id} (bare mod name, last on the command line)");
        }
        else
        {
            WriteLine($"[new-plugin] build or deploy from the project: {pluginCmd} build | deploy | configure");
            if (modsRoot.Length > 0)
            {
                WriteLine($"[new-plugin] ModsRoot: {modsRoot} (change with plugin.cmd configure or --mods-root <folder>)");
            }
        }
    }
}
