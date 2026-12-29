using System;
using System.Collections.Generic;
using System.Reflection;
using Xunit;

namespace CK2Options.Tests
{
    /// <summary>Runs the mod's [Fact] and [Theory] cases without a test framework package.</summary>
    internal static class Program
    {
        private static int Main()
        {
            Console.Out.NewLine = "\n";
            int passed = 0;
            int failed = 0;
            var types = new List<Type>(typeof(Program).Assembly.GetTypes());
            types.Sort((left, right) => string.CompareOrdinal(left.FullName, right.FullName));
            foreach (Type type in types)
            {
                MethodInfo[] methods = type.GetMethods(BindingFlags.Public | BindingFlags.Instance);
                Array.Sort(methods, (left, right) => string.CompareOrdinal(left.Name, right.Name));
                foreach (MethodInfo method in methods)
                {
                    bool isFact = method.GetCustomAttribute<FactAttribute>() is not null;
                    bool isTheory = method.GetCustomAttribute<TheoryAttribute>() is not null;
                    if (!isFact && !isTheory)
                        continue;

                    var cases = new List<object?[]>();
                    if (isTheory)
                    {
                        foreach (InlineDataAttribute data in method.GetCustomAttributes<InlineDataAttribute>())
                            cases.Add(data.Data);
                    }
                    else
                    {
                        cases.Add(Array.Empty<object?>());
                    }

                    object instance = Activator.CreateInstance(type)!;
                    for (int index = 0; index < cases.Count; index++)
                    {
                        string label = type.Name + "." + method.Name + (cases.Count > 1 ? "[" + index + "]" : "");
                        try
                        {
                            method.Invoke(instance, cases[index]);
                            passed += 1;
                        }
                        catch (TargetInvocationException exception)
                        {
                            failed += 1;
                            Console.WriteLine("FAIL " + label + ": " + (exception.InnerException?.Message ?? exception.Message));
                        }
                    }
                }
            }

            Console.WriteLine(passed + " passed, " + failed + " failed");
            return failed == 0 ? 0 : 1;
        }
    }
}
