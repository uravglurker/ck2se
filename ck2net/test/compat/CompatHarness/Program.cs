using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;
using Ck2Net.Api;
using Ck2Net.Host;

/// <summary>The v1 compatibility harness.</summary>
internal static unsafe class Program
{
    private static readonly List<string> Lines = new();
    private static int _checks;
    private static int _failures;

    private static int Main()
    {
        var table = new Ck2NetRuntime.Table
        {
            Version = Ck2NetRuntime.Version,
            Log = (delegate* unmanaged[Cdecl]<int, byte*, int, void>)&OnLog,
        };
        int bound = Ck2NetRuntime.Bind((nint)(&table));
        Check(bound == Ck2NetRuntime.BindOk, $"the stand-in table binds (result {bound})");
        if (bound != Ck2NetRuntime.BindOk)
            return Finish();

        CheckMapping();

        string folder = Path.Combine(AppContext.BaseDirectory, "mods", "legacy");
        Check(File.Exists(Path.Combine(folder, "LegacyV1.dll")),
            "the v1 mod was copied into mods\\legacy");

        int result = ModLoader.LoadFolder(folder);
        Check(result == 1, $"the v1 mod is one rejected mod (result {result})");
        Check(!Lines.Exists(line => line.Contains("configured", StringComparison.Ordinal)),
            "the v1 mod never configured");

        const string expected =
            "ck2net: mod 'legacy' was built against an older Ck2Net.Api: " +
            "'Ck2Net.Api.EventDefinition' is now 'Ck2Net.Api.Event'; " +
            "rebuild the mod against the host's Ck2Net.Api (docs/ck2net.md, Compatibility)";
        Check(Lines.Contains(expected), "the refusal names both types in one line");
        Check(!Lines.Exists(line => line.Contains("TypeLoadException", StringComparison.Ordinal)),
            "no raw TypeLoadException reached the log");

        return Finish();
    }

    /// <summary>The rule behind the message, exercised for every rename shape without a second assembly each: Definition and Base strip to the entity.</summary>
    private static void CheckMapping()
    {
        Check(ModLoader.Replacement("Ck2Net.Api.EventDefinition") == "Ck2Net.Api.Event",
            "EventDefinition maps to Event");
        Check(ModLoader.Replacement("Ck2Net.Api.DecisionDefinition") == "Ck2Net.Api.Decision",
            "DecisionDefinition maps to Decision");
        Check(ModLoader.Replacement("Ck2Net.Api.BuildingDefinition") == "Ck2Net.Api.Building",
            "BuildingDefinition maps to Building");
        Check(ModLoader.Replacement("Ck2Net.Api.EventOptionBase") == "Ck2Net.Api.EventOption",
            "EventOptionBase maps to EventOption");
        Check(ModLoader.Replacement("Ck2Net.Api.EventBase") == "Ck2Net.Api.Event",
            "EventBase maps to Event");
        Check(ModLoader.Replacement("Ck2Net.Api.ModifierDefinition") == null,
            "a type that still exists is not reported as retired");
        Check(ModLoader.Replacement("Ck2Net.Api.HousingBase") == null,
            "a suffix that names no Api type is not guessed at");
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(CallConvCdecl) })]
    private static void OnLog(int level, byte* utf8, int length)
    {
        string text = Encoding.UTF8.GetString(utf8, length);
        Lines.Add(text);
        Console.WriteLine($"[log {level}] {text}");
    }

    private static void Check(bool condition, string what)
    {
        _checks++;
        Console.WriteLine((condition ? "ok   " : "FAIL ") + what);
        if (!condition)
            _failures++;
    }

    private static int Finish()
    {
        Console.WriteLine(_failures == 0
            ? $"compat harness: {_checks} check(s) passed"
            : $"compat harness: {_checks} check(s), {_failures} failure(s)");
        return _failures == 0 ? 0 : 1;
    }
}
