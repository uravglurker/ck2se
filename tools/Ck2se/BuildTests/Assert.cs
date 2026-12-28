using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace Ck2se.BuildTests;

internal static class Check
{
    public static void Equal<T>(T expected, T actual, string? message = null)
    {
        if (!EqualityComparer<T>.Default.Equals(expected, actual))
        {
            throw new Exception((message ?? "values differ") + ": expected [" + expected + "], got [" + actual + "]");
        }
    }

    public static void True(bool condition, string? message = null)
    {
        if (!condition)
        {
            throw new Exception(message ?? "expected true");
        }
    }

    public static void False(bool condition, string? message = null)
    {
        if (condition)
        {
            throw new Exception(message ?? "expected false");
        }
    }

    public static void Contains(string text, string expected, string? message = null)
    {
        if (!text.Contains(expected, StringComparison.Ordinal))
        {
            throw new Exception((message ?? "missing text") + ": expected [" + expected + "] in [" + text + "]");
        }
    }

    public static void Throws<T>(Action action, string contains, string? message = null)
        where T : Exception
    {
        try
        {
            action();
        }
        catch (T ex)
        {
            if (!ex.Message.Contains(contains, StringComparison.Ordinal))
            {
                throw new Exception((message ?? "message mismatch") + ": expected [" + contains + "] in [" + ex.Message + "]");
            }

            return;
        }
        catch (Exception ex)
        {
            throw new Exception((message ?? "wrong exception") + ": expected " + typeof(T).Name + ", got " + ex.GetType().Name + ": " + ex.Message);
        }

        throw new Exception((message ?? "expected failure") + ": expected " + typeof(T).Name);
    }
}

internal sealed class TestRunner
{
    private readonly List<(string Name, Action Body, bool Serial)> _tests = new();

    public void Add(string name, Action body)
    {
        _tests.Add((name, body, false));
    }

    public void AddSerial(string name, Action body)
    {
        _tests.Add((name, body, true));
    }

    private static string RunOne(string name, Action body)
    {
        try
        {
            body();
            return "ok " + name;
        }
        catch (Exception ex)
        {
            return "FAIL " + name + ": " + ex.Message;
        }
    }

    public int Run()
    {
        var results = new string[_tests.Count];
        using var limit = new System.Threading.SemaphoreSlim(16);
        var parallel = new List<System.Threading.Tasks.Task>();
        for (int i = 0; i < _tests.Count; i++)
        {
            int index = i;
            if (_tests[i].Serial)
            {
                continue;
            }

            parallel.Add(System.Threading.Tasks.Task.Run(() =>
            {
                limit.Wait();
                try
                {
                    results[index] = RunOne(_tests[index].Name, _tests[index].Body);
                }
                finally
                {
                    limit.Release();
                }
            }));
        }

        System.Threading.Tasks.Task.WaitAll(parallel.ToArray());
        for (int i = 0; i < _tests.Count; i++)
        {
            if (_tests[i].Serial)
            {
                results[i] = RunOne(_tests[i].Name, _tests[i].Body);
            }
        }

        int failures = 0;
        int passed = 0;
        for (int i = 0; i < _tests.Count; i++)
        {
            Console.WriteLine(results[i]);
            if (results[i].StartsWith("FAIL ", StringComparison.Ordinal))
            {
                failures += 1;
            }
            else
            {
                passed += 1;
            }
        }

        Console.WriteLine(passed + " passed, " + failures + " failed");
        return failures == 0 ? 0 : 1;
    }
}

internal static class Temp
{
    public static string Dir(string prefix)
    {
        string path = Path.Combine(Path.GetTempPath(), prefix + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(path);
        return path;
    }

    public static void Write(string path, string content)
    {
        string? directory = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(directory))
        {
            Directory.CreateDirectory(directory);
        }

        File.WriteAllBytes(path, new UTF8Encoding(false).GetBytes(content));
    }
}
