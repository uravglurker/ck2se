using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;
using Ck2Net.Api;

namespace Ck2Net.Surface;

internal static class Program
{
    private const BindingFlags PublicDeclared =
        BindingFlags.Public | BindingFlags.Instance | BindingFlags.Static | BindingFlags.DeclaredOnly;

    private const string Usage =
        "usage: Ck2Net.Surface [--self-test | --list | --image [dir] | --run <csv> [dir] | --diff <old> <new> | " +
        "--expect <csv> [witness] | --validate [dir] | --fixture <dir> | " +
        "--sample-witness <dir> <log>]; " +
        "no argument runs --self-test";

    private static int Main(string[] args)
    {
        if (args.Length == 0 || args[0] == "--self-test")
            return SelfTest();

        if (args[0] == "--list")
            return List();

        if (args[0] == "--image")
            return ImageSelfTest.Run(args.Length > 1 ? args[1] : null);

        if (args[0] == "--run")
            return ImageModes.Run(args.Length > 1 ? args[1] : null, args.Length > 2 ? args[2] : null);

        if (args[0] == "--diff")
            return ImageModes.Diff(args.Length > 1 ? args[1] : null, args.Length > 2 ? args[2] : null);

        if (args[0] == "--expect")
            return ImageModes.Expect(args.Length > 1 ? args[1] : null, args.Length > 2 ? args[2] : null);

        if (args[0] == "--validate")
            return Validate.Run(args.Length > 1 ? args[1] : null);

        if (args[0] == "--fixture")
            return CorpusSelfTest.RunFixture(args.Length > 1 ? args[1] : null);

        if (args[0] == "--sample-witness")
            return SampleWitness.Run(args.Length > 1 ? args[1] : null, args.Length > 2 ? args[2] : null);

        Console.Error.WriteLine($"unknown argument '{args[0]}'; {Usage}");
        return 2;
    }

    private static int SelfTest()
    {
        HarnessReport.Reset();
        int content = ContentSelfTest.Run();
        int scope = ScopeSelfTest.Run();
        int bases = BaseSelfTest.Run();
        int corpus = CorpusSelfTest.Run();
        int image = ImageSelfTest.Run(null);
        int runner = RunnerSelfTest.Run(null);
        int registration = RegistrationSelfTest.Run();
        int world = WorldSelfTest.Run();
        int ui = UiSelfTest.Run();
        int uiRuntime = UiRuntimeSelfTest.Run();
        int keybind = KeybindSelfTest.Run();
        int coSave = CoSaveSelfTest.Run();
        int customModifier = CustomModifierSelfTest.Run();
        int dynamicModifier = DynamicModifierSelfTest.Run();
        int sprite = SpriteSelfTest.Run();
        const int Tests = 15;
        int skipped = HarnessReport.Skipped.Count;
        Console.WriteLine("self-test: " + (Tests - skipped) + " of " + Tests + " test(s) ran, " +
            skipped + " skipped" +
            (skipped == 0
                ? " - every proof in the suite ran"
                : ": " + string.Join("; ", HarnessReport.Skipped)));
        return content != 0 ? content
            : scope != 0 ? scope
            : bases != 0 ? bases
            : corpus != 0 ? corpus
            : image != 0 ? image
            : runner != 0 ? runner
            : registration != 0 ? registration
            : world != 0 ? world
            : ui != 0 ? ui
            : uiRuntime != 0 ? uiRuntime
            : keybind != 0 ? keybind
            : coSave != 0 ? coSave
            : customModifier != 0 ? customModifier
            : dynamicModifier != 0 ? dynamicModifier
            : sprite;
    }

    private static int List()
    {
        Assembly assembly = typeof(Character).Assembly;
        Console.WriteLine($"assembly {assembly.GetName().Name} {assembly.GetName().Version}");

        foreach (Type type in assembly.GetExportedTypes().OrderBy(t => t.FullName, StringComparer.Ordinal))
        {
            Console.WriteLine($"type {type.FullName} ({Kind(type)}){Supertypes(type)}");
            foreach (string line in Members(type).OrderBy(line => line, StringComparer.Ordinal))
                Console.WriteLine($"  {line}");
        }

        return 0;
    }

    private static IEnumerable<string> Members(Type type)
    {
        foreach (ConstructorInfo ctor in type.GetConstructors(PublicDeclared))
            yield return $"ctor {type.Name}({Parameters(ctor)})";

        foreach (PropertyInfo property in type.GetProperties(PublicDeclared))
        {
            var accessors = new List<string>();
            if (property.GetMethod is { IsPublic: true })
                accessors.Add("get");
            if (property.SetMethod is { IsPublic: true })
                accessors.Add("set");
            yield return $"property {property.Name} : {TypeName(property.PropertyType)} [{string.Join("; ", accessors)}]";
        }

        foreach (MethodInfo method in type.GetMethods(PublicDeclared))
        {
            if (method.IsSpecialName)
                continue;
            yield return $"method {method.Name}({Parameters(method)}) : {TypeName(method.ReturnType)}";
        }

        foreach (FieldInfo field in type.GetFields(PublicDeclared))
            yield return $"field {field.Name} : {TypeName(field.FieldType)}";

        foreach (EventInfo @event in type.GetEvents(PublicDeclared))
            yield return $"event {@event.Name} : {TypeName(@event.EventHandlerType)}";
    }

    private static string Parameters(MethodBase method) =>
        string.Join(", ", method.GetParameters().Select(p => $"{TypeName(p.ParameterType)} {p.Name}"));

    private static string Kind(Type type) =>
        type.IsEnum ? "enum"
        : type.IsInterface ? "interface"
        : type.IsValueType ? "struct"
        : type.IsAbstract && type.IsSealed ? "static class"
        : type.IsAbstract ? "abstract class"
        : "class";

    private static string Supertypes(Type type)
    {
        var names = new List<string>();
        Type? baseType = type.BaseType;
        if (baseType is not null && baseType != typeof(object) && baseType != typeof(ValueType))
            names.Add(TypeName(baseType));
        names.AddRange(type.GetInterfaces().Select(TypeName).OrderBy(name => name, StringComparer.Ordinal));
        return names.Count == 0 ? string.Empty : $" : {string.Join(", ", names)}";
    }

    private static string TypeName(Type? type)
    {
        if (type is null)
            return "?";
        if (type.IsByRef)
            return $"ref {TypeName(type.GetElementType())}";
        if (type.IsArray)
            return $"{TypeName(type.GetElementType())}[]";
        if (type.IsGenericType)
        {
            string name = type.Name;
            int tick = name.IndexOf('`');
            if (tick >= 0)
                name = name[..tick];
            return $"{name}<{string.Join(", ", type.GetGenericArguments().Select(TypeName))}>";
        }

        return type == typeof(void) ? "void"
            : type == typeof(int) ? "int"
            : type == typeof(bool) ? "bool"
            : type == typeof(string) ? "string"
            : type.Namespace == "System" ? type.Name
            : type.FullName ?? type.Name;
    }
}

/// <summary>What the self-test suite could not run.</summary>
internal static class HarnessReport
{
    private static readonly List<string> _skipped = new();

    internal static IReadOnlyList<string> Skipped => _skipped;

    internal static void Reset() => _skipped.Clear();

    internal static void Skip(string name, string why) => _skipped.Add(name + " (" + why + ")");
}
