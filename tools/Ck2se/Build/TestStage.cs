using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using System.Threading.Tasks;

namespace Ck2se.Build;

public sealed partial class BuildContext
{
    // Native tests with a known, tracked failure (see docs/build.md, Known failing
    // test). The default test verb excludes them from ctest with a visible note so
    // the default pipeline is green; --include-known-failures runs every registered
    // test. Empty: every registered test is expected to pass.
    private static readonly string[] KnownFailingNativeTests = Array.Empty<string>();

    private void InvokeNativeTests()
    {
        var ctestArgs = new List<string> { "--preset", Preset, "--output-on-failure" };
        if (!IncludeKnownFailures && KnownFailingNativeTests.Length > 0)
        {
            string pattern = "^(" + string.Join("|", KnownFailingNativeTests) + ")$";
            ctestArgs.Add("-E");
            ctestArgs.Add(pattern);
            WriteLine(
                $"[build] note: excluding known-failing native test(s) from the default run: {string.Join(", ", KnownFailingNativeTests)}. " +
                "Pass --include-known-failures to run every registered test.");
        }
        else if (IncludeKnownFailures)
        {
            WriteLine("[build] note: --include-known-failures set; every registered test runs.");
        }

        InvokeTool($"ctest --preset {Preset}", Toolchain.CTestExe, ctestArgs);
    }

    private void InvokePublicationGate()
    {
        _ = ToolchainDiscovery.FindGitExe();
        InvokeTool(
            "publication gate (non-zero hits fail)",
            Toolchain.DotnetExe,
            new[] { Toolchain.PublicationDll, "--root", RepoRoot },
            hint: "Fix the hits or add a reasoned allowlist entry; see CONTRIBUTING.md.");
    }

    // Tier B: these read the CK2game.exe given with --game (read-only; the game is
    // never launched). A bare `ck2se test` stays Tier A game-free even when a
    // game.exe is saved or CK2_GAME_EXE is exported; Tier B is opt-in via --game.
    private void InvokeGameRequiredTests()
    {
        if (!Options.GameRequested)
        {
            WriteLine(
                "[build] note: Tier B (game-required) skipped: the CK2AL resolver, ledger and generator " +
                "checks, the image-gated plugin harness mode and the Surface localisation proof need a " +
                "CK2 3.3.3 game executable. Pass '--game' (CK2_GAME_EXE or saved game.exe) or " +
                "'--game <path to CK2game.exe>' to run them.");
            if (!DryRun)
            {
                AddSuiteResult("Tier B game-required", "skipped (pass --game)");
            }

            return;
        }

        if (string.IsNullOrEmpty(GameExe))
        {
            throw new BuildException(GameBuild.NoGameExe());
        }

        if (!File.Exists(GameExe))
        {
            throw new BuildException(GameBuild.MissingGameExe(GameExe, "test --game"));
        }

        string gamePath = Path.GetFullPath(GameExe);
        string bin = PathOf("ck2al", "dist", "ck2al-3-3-3-0.bin");
        string ledger = PathOf("ck2al", "gen", "ledger.csv");
        string resolveExe = PathOf("build", "bin", Config, "tests", "ck2al_resolve_test.exe");
        string scratch = PathOf("build", "ck2al-test");
        if (!Directory.Exists(scratch) && !DryRun)
        {
            Directory.CreateDirectory(scratch);
        }

        string tampered = Path.Combine(scratch, "tampered-ck2al.bin");
        InvokeTool(
            "game-required: ck2al resolver test",
            resolveExe,
            new[] { bin, gamePath, tampered, ledger },
            workingDirectory: scratch);
        if (!DryRun)
        {
            Match? result = LastOutputMatch(@"RESULT: (PASS|FAIL) \((\d+) failure");
            Match? vectors = LastOutputMatch(@"^\s*(\d+)/(\d+) resolved to the expected RVA");
            if (result is not null)
            {
                string summary = $"RESULT {result.Groups[1].Value}, {result.Groups[2].Value} failure(s)";
                if (vectors is not null)
                {
                    summary += $", {vectors.Groups[1].Value}/{vectors.Groups[2].Value} vectors";
                }

                AddSuiteResult("ck2al resolver test (Tier B)", summary);
            }
            else
            {
                AddSuiteResult("ck2al resolver test (Tier B)", "passed");
            }
        }

        InvokeTool(
            "game-required: ck2al ledger test",
            Toolchain.DotnetExe,
            new[] { Toolchain.ToolsDll, "ck2al-ledger-test", gamePath });
        if (!DryRun)
        {
            Match? match = LastOutputMatch(@"ledger test: (\d+) check\(s\), (\d+) failure\(s\)");
            if (match is not null)
            {
                AddSuiteResult("ck2al ledger test (Tier B)", $"{match.Groups[1].Value} check(s), {match.Groups[2].Value} failure(s)");
            }
            else
            {
                AddSuiteResult("ck2al ledger test (Tier B)", "passed");
            }
        }

        InvokeTool(
            "game-required: ck2al generate --check",
            Toolchain.DotnetExe,
            new[] { Toolchain.ToolsDll, "ck2al-generate", "--exe", gamePath, "--check" });
        if (!DryRun)
        {
            Match? match = LastOutputMatch(@"\[ck2al\] check\s+OK: (\d+) committed outputs match this generation");
            if (match is not null)
            {
                AddSuiteResult("ck2al generate --check (Tier B)", $"{match.Groups[1].Value} committed outputs match");
            }
            else
            {
                AddSuiteResult("ck2al generate --check (Tier B)", "passed");
            }
        }

        try
        {
            Environment.SetEnvironmentVariable("CK2_GAME_EXE", gamePath);
            InvokeTool(
                "game-required: Surface --self-test (shipped localisation)",
                Toolchain.DotnetExe,
                new[] { Toolchain.SurfaceDll, "--self-test" });
            if (!DryRun)
            {
                string localisation = LastOutputText.Contains("shipped localisation is not checked", StringComparison.Ordinal)
                    ? "localisation not checked"
                    : "shipped localisation checked";
                Match? match = LastOutputMatch(@"self-test: (\d+) of (\d+) test\(s\) ran, (\d+) skipped");
                if (match is not null)
                {
                    AddSuiteResult(
                        "Surface --self-test (Tier B)",
                        $"{match.Groups[1].Value}/{match.Groups[2].Value} proofs ran, {match.Groups[3].Value} skipped; {localisation}");
                }
                else
                {
                    AddSuiteResult("Surface --self-test (Tier B)", localisation);
                }
            }
        }
        finally
        {
            Environment.SetEnvironmentVariable("CK2_GAME_EXE", null);
        }
    }

    private sealed class SuiteOutcome
    {
        public string Name { get; init; } = "";
        public string Text { get; init; } = "";
        public double Seconds { get; init; }
        public List<(string Suite, string Count)> Results { get; init; } = new();
        public Exception? Error { get; init; }
    }

    private (string Name, Action Body)[] TestSuites()
    {
        return new (string Name, Action Body)[]
        {
            ("native tests (ctest)", () =>
            {
                InvokeNativeTests();
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"tests passed, (\d+) tests failed out of (\d+)");
                    if (match is not null)
                    {
                        int failed = int.Parse(match.Groups[1].Value);
                        int run = int.Parse(match.Groups[2].Value);
                        int passed = run - failed;
                        int excluded = IncludeKnownFailures ? 0 : KnownFailingNativeTests.Length;
                        string summary = $"{passed}/{run} passed ({run + excluded} registered";
                        if (excluded > 0)
                        {
                            summary += $"; {excluded} known-failing excluded: {string.Join(", ", KnownFailingNativeTests)}";
                        }

                        summary += ")";
                        AddSuiteResult("native ctest", summary);
                    }
                    else
                    {
                        AddSuiteResult("native ctest", "passed");
                    }
                }
            }),
            ("tool tests", () =>
            {
                InvokeTool("ToolsTests", Toolchain.DotnetExe, new[] { Toolchain.ToolsTestsDll });
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"(\d+) passed, (\d+) failed");
                    if (match is not null)
                    {
                        AddSuiteResult("tool tests (Ck2se.ToolsTests)", $"{match.Groups[1].Value} passed, {match.Groups[2].Value} failed");
                    }
                    else
                    {
                        AddSuiteResult("tool tests (Ck2se.ToolsTests)", "passed");
                    }
                }
            }),
            ("build tool tests", () =>
            {
                InvokeTool("BuildTests", Toolchain.DotnetExe, new[] { Toolchain.BuildTestsDll });
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"(\d+) passed, (\d+) failed");
                    if (match is not null)
                    {
                        AddSuiteResult("build tool tests (Ck2se.BuildTests)", $"{match.Groups[1].Value} passed, {match.Groups[2].Value} failed");
                    }
                    else
                    {
                        AddSuiteResult("build tool tests (Ck2se.BuildTests)", "passed");
                    }
                }
            }),
            ("sample tests", () =>
            {
                InvokeTool("HearthlightTests", Toolchain.DotnetExe, new[] { Toolchain.HearthlightTestsDll });
                if (!DryRun)
                {
                    int pick = Regex.Matches(LastOutputText, @"^\[pick\] ok\s+", RegexOptions.Multiline).Count;
                    int weighted = Regex.Matches(LastOutputText, @"^\[weighted\] ok\s+", RegexOptions.Multiline).Count;
                    int failed = Regex.Matches(LastOutputText, @"^\[(?:pick|weighted)\] FAIL\s+", RegexOptions.Multiline).Count;
                    AddSuiteResult(
                        "sample tests (HearthlightTests)",
                        $"{pick + weighted} checks passed, {failed} failed ({pick} pick, {weighted} weighted)");
                }
            }),
            ("ck2options mod tests", () =>
            {
                InvokeTool("Ck2OptionsTests", Toolchain.DotnetExe, new[] { Toolchain.OptionsTestsDll });
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"(\d+) passed, (\d+) failed");
                    if (match is not null)
                    {
                        AddSuiteResult("ck2options mod tests", $"{match.Groups[1].Value} passed, {match.Groups[2].Value} failed");
                    }
                    else
                    {
                        AddSuiteResult("ck2options mod tests", "passed");
                    }
                }
            }),
            ("surface self-test and validate", () =>
            {
                InvokeTool("Surface --self-test", Toolchain.DotnetExe, new[] { Toolchain.SurfaceDll, "--self-test" });
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"self-test: (\d+) of (\d+) test\(s\) ran, (\d+) skipped");
                    if (match is not null)
                    {
                        AddSuiteResult(
                            "Surface --self-test",
                            $"{match.Groups[1].Value}/{match.Groups[2].Value} proofs ran, {match.Groups[3].Value} skipped");
                    }
                    else
                    {
                        AddSuiteResult("Surface --self-test", "passed");
                    }
                }

                InvokeTool("Surface --validate", Toolchain.DotnetExe, new[] { Toolchain.SurfaceDll, "--validate" });
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"validate: (\d+) kinds, ([\d,]+) rows, (\d+) failure\(s\)");
                    if (match is not null)
                    {
                        AddSuiteResult(
                            "Surface --validate",
                            $"{match.Groups[2].Value} rows, {match.Groups[1].Value} kinds, {match.Groups[3].Value} failures");
                    }
                    else
                    {
                        AddSuiteResult("Surface --validate", "passed");
                    }
                }
            }),
            ("v1 compatibility harness", () =>
            {
                string compatDll = PathOf(
                    "ck2net", "test", "compat", "CompatHarness", "bin", Toolchain.DotnetConfig, "net10.0", "CompatHarness.dll");
                InvokeTool("CompatHarness", Toolchain.DotnetExe, new[] { compatDll });
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"compat harness: (\d+) check\(s\) passed");
                    if (match is not null)
                    {
                        AddSuiteResult("v1 compatibility harness", $"{match.Groups[1].Value} checks passed");
                    }
                    else
                    {
                        AddSuiteResult("v1 compatibility harness", "passed");
                    }
                }
            }),
            ("ck2net host fixtures and sample runs", () =>
            {
                InvokeHostBuild(true);
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"\[ck2net\] test-host fixtures: (\d+) run\(s\) passed");
                    string runs = match is not null ? $"{match.Groups[1].Value} runs passed" : "passed";
                    int witnesses = Regex.Matches(LastOutputText, @"sample witness: ok - ").Count;
                    string witness = witnesses >= 2 ? "2 ok" : witnesses == 1 ? "1 ok (partial)" : "not confirmed";
                    AddSuiteResult("ck2net test-host fixtures", $"{runs}; sample runs + witnesses {witness}");
                }
            }),
            ("ck2net plugin harness", InvokePluginHarness),
            ("publication gate", () =>
            {
                InvokePublicationGate();
                if (!DryRun)
                {
                    Match? match = LastOutputMatch(@"Total: (\d+) unallowlisted hit\(s\), (\d+) allowlisted \((\d+) [^)]*? checked, (\d+) binary skipped\)");
                    if (match is not null)
                    {
                        AddSuiteResult(
                            "publication gate",
                            $"{match.Groups[1].Value} unallowlisted, {match.Groups[2].Value} allowlisted ({match.Groups[3].Value} files checked, {match.Groups[4].Value} binary skipped)");
                    }
                    else
                    {
                        AddSuiteResult("publication gate", "passed");
                    }
                }
            }),
        };
    }

    public void TestStage()
    {
        _ = CollectSuiteResults();
        string? savedGameExe = Environment.GetEnvironmentVariable("CK2_GAME_EXE");
        Environment.SetEnvironmentVariable("CK2_GAME_EXE", null);
        try
        {
            (string Name, Action Body)[] suites = TestSuites();
            if (DryRun)
            {
                foreach ((string name, Action body) in suites)
                {
                    InvokeStep(name, body);
                }

                InvokeStep("game-required tests (Tier B, optional)", InvokeGameRequiredTests);
                ShowTestSummary();
                return;
            }

            Task<SuiteOutcome>[] tasks = suites
                .Select(suite => Task.Run(() =>
                {
                    BeginSuiteCapture();
                    var watch = Stopwatch.StartNew();
                    Exception? error = null;
                    try
                    {
                        suite.Body();
                    }
                    catch (Exception exception)
                    {
                        error = exception;
                    }

                    watch.Stop();
                    List<(string Suite, string Count)> results = CollectSuiteResults();
                    string text = EndSuiteCapture();
                    return new SuiteOutcome
                    {
                        Name = suite.Name,
                        Text = text,
                        Seconds = watch.Elapsed.TotalSeconds,
                        Results = results,
                        Error = error,
                    };
                }))
                .ToArray();
            Task.WaitAll(tasks);
            Exception? firstError = null;
            foreach (Task<SuiteOutcome> task in tasks)
            {
                SuiteOutcome outcome = task.Result;
                WriteLine();
                WriteLine($"[build] ==> {outcome.Name}");
                string text = outcome.Text;
                if (text.Length > 0)
                {
                    string trimmed = text.EndsWith('\n') ? text[..^1] : text;
                    foreach (string line in trimmed.Split('\n'))
                    {
                        WriteLine(line);
                    }
                }

                WriteLine(string.Format(CultureInfo.InvariantCulture, "[build] <== {0}  ({1:0.0}s)", outcome.Name, outcome.Seconds));
                RecordTiming(outcome.Name, outcome.Seconds);
                foreach ((string suite, string count) in outcome.Results)
                {
                    AddSuiteResult(suite, count);
                }

                if (outcome.Error != null && firstError == null)
                {
                    firstError = outcome.Error;
                }
            }

            if (firstError != null)
            {
                throw firstError;
            }

            InvokeStep("game-required tests (Tier B, optional)", InvokeGameRequiredTests);
            ShowTestSummary();
        }
        finally
        {
            Environment.SetEnvironmentVariable("CK2_GAME_EXE", savedGameExe);
        }
    }
}
