using System;
using System.Collections;
using System.Collections.Generic;
using System.Linq;

namespace Xunit
{
    // The mod tests were written against xUnit; the repository keeps every test project
    // package-free, so this is the small subset of the xUnit surface they use.

    [AttributeUsage(AttributeTargets.Method)]
    public sealed class FactAttribute : Attribute
    {
    }

    [AttributeUsage(AttributeTargets.Method)]
    public sealed class TheoryAttribute : Attribute
    {
    }

    [AttributeUsage(AttributeTargets.Method, AllowMultiple = true)]
    public sealed class InlineDataAttribute : Attribute
    {
        public InlineDataAttribute(params object?[] data)
        {
            Data = data;
        }

        public object?[] Data { get; }
    }

    public sealed class AssertFailedException : Exception
    {
        public AssertFailedException(string message)
            : base(message)
        {
        }
    }

    public static class Assert
    {
        public static void True(bool condition, string? message = null)
        {
            if (!condition)
                throw new AssertFailedException(message ?? "expected true");
        }

        public static void False(bool condition, string? message = null)
        {
            if (condition)
                throw new AssertFailedException(message ?? "expected false");
        }

        public static void Null(object? value)
        {
            if (value is not null)
                throw new AssertFailedException("expected null, got [" + value + "]");
        }

        public static void NotNull(object? value)
        {
            if (value is null)
                throw new AssertFailedException("expected non-null");
        }

        public static void Same(object? expected, object? actual)
        {
            if (!ReferenceEquals(expected, actual))
                throw new AssertFailedException("expected the same instance");
        }

        public static T IsType<T>(object? value)
        {
            if (value is null || value.GetType() != typeof(T))
                throw new AssertFailedException("expected type " + typeof(T).Name + ", got " + (value is null ? "null" : value.GetType().Name));
            return (T)value;
        }

        public static void Equal<T>(T expected, T actual, string? message = null)
        {
            if (expected is IEnumerable left && actual is IEnumerable right &&
                expected is not string && actual is not string)
            {
                var leftItems = left.Cast<object?>().ToList();
                var rightItems = right.Cast<object?>().ToList();
                if (leftItems.Count != rightItems.Count || !leftItems.SequenceEqual(rightItems))
                    throw new AssertFailedException((message ?? "sequences differ") + ": expected [" + Describe(leftItems) + "], got [" + Describe(rightItems) + "]");
                return;
            }

            if (!EqualityComparer<T>.Default.Equals(expected, actual))
                throw new AssertFailedException((message ?? "values differ") + ": expected [" + expected + "], got [" + actual + "]");
        }

        public static void Equal<T>(IEnumerable<T> expected, IEnumerable<T> actual, string? message = null)
        {
            List<T> leftItems = expected.ToList();
            List<T> rightItems = actual.ToList();
            if (leftItems.Count != rightItems.Count || !leftItems.SequenceEqual(rightItems))
                throw new AssertFailedException((message ?? "sequences differ") + ": expected [" + string.Join(", ", leftItems) + "], got [" + string.Join(", ", rightItems) + "]");
        }

        public static void Contains(string expectedSubstring, string actualString, StringComparison comparison = StringComparison.Ordinal)
        {
            if (actualString is null || actualString.IndexOf(expectedSubstring, comparison) < 0)
                throw new AssertFailedException("expected [" + expectedSubstring + "] in [" + actualString + "]");
        }

        public static void Empty(IEnumerable collection)
        {
            foreach (object? item in collection)
            {
                _ = item;
                throw new AssertFailedException("expected an empty collection");
            }
        }

        public static object? Single(IEnumerable collection)
        {
            object? only = null;
            int count = 0;
            foreach (object? item in collection)
            {
                only = item;
                count += 1;
            }

            if (count != 1)
                throw new AssertFailedException("expected exactly one element, got " + count);
            return only;
        }

        private static string Describe(IEnumerable<object?> items)
        {
            return string.Join(", ", items.Select(item => item is null ? "null" : item.ToString()));
        }
    }
}
