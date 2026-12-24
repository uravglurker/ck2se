using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.RegularExpressions;
using Ck2se.Tools;

namespace Ck2se.ToolsTests;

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

    public static void Match(string text, string pattern, RegexOptions options = RegexOptions.None)
    {
        if (!Regex.IsMatch(text, pattern, options))
        {
            throw new Exception("expected match /" + pattern + "/ in:\n" + text);
        }
    }

    public static void Match(string text, string pattern, string message)
    {
        if (!Regex.IsMatch(text, pattern))
        {
            throw new Exception(message + ": expected match /" + pattern + "/ in:\n" + text);
        }
    }

    public static void DoesNotMatch(string text, string pattern, string? message = null, RegexOptions options = RegexOptions.None)
    {
        if (Regex.IsMatch(text, pattern, options))
        {
            throw new Exception((message ?? "unexpected match") + " /" + pattern + "/ in:\n" + text);
        }
    }

    public static void ThrowsMatch(Action action, string pattern)
    {
        try
        {
            action();
        }
        catch (ToolException ex)
        {
            if (!Regex.IsMatch(ex.Message, pattern))
            {
                throw new Exception("message does not match /" + pattern + "/: " + ex.Message);
            }

            return;
        }

        throw new Exception("expected a failure matching /" + pattern + "/");
    }

    public static void ThrowsContains(Action action, string expected)
    {
        try
        {
            action();
        }
        catch (ToolException ex)
        {
            if (!ex.Message.Contains(expected, StringComparison.Ordinal))
            {
                throw new Exception("message does not contain [" + expected + "]: " + ex.Message);
            }

            return;
        }

        throw new Exception("expected a failure containing [" + expected + "]");
    }
}

internal sealed class TestRunner
{
    private readonly List<(string Name, Action Body)> _tests = new();

    public void Add(string name, Action body)
    {
        _tests.Add((name, body));
    }

    public int Run()
    {
        int failures = 0;
        int passed = 0;
        foreach ((string name, Action body) in _tests)
        {
            try
            {
                body();
                passed += 1;
                Console.WriteLine("ok " + name);
            }
            catch (Exception ex)
            {
                failures += 1;
                Console.WriteLine("FAIL " + name + ": " + ex.Message);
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

        File.WriteAllBytes(path, new System.Text.UTF8Encoding(false).GetBytes(content));
    }

    public static string Read(string path)
    {
        return new System.Text.UTF8Encoding(false).GetString(File.ReadAllBytes(path));
    }
}
