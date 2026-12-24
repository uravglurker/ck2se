using System;
using Hearthlight.Vocabulary;

namespace HearthlightTests
{
    /// <summary>
    /// Pick's slot arithmetic. The walk over a live CharacterSpan needs a host table, so the
    /// empty-set guard and the wrap rule are pinned through Slot, the one calculation the walk
    /// applies to the container's count.
    /// </summary>
    internal static class PickTests
    {
        private static void Check(string what, bool ok, ref int failures)
        {
            Console.WriteLine("[pick] " + (ok ? "ok   " : "FAIL ") + what);
            if (!ok)
                failures += 1;
        }

        internal static int Run()
        {
            int failures = 0;
            Check("an empty set answers -1", Pick.Slot(0, 0) == -1, ref failures);
            Check("a draw into an empty set still answers -1", Pick.Slot(0, 9) == -1, ref failures);
            Check("a negative count is empty too", Pick.Slot(-3, 1) == -1, ref failures);
            Check("draw 0 of 3 is the first element", Pick.Slot(3, 0) == 0, ref failures);
            Check("draw 2 of 3 is the last element", Pick.Slot(3, 2) == 2, ref failures);
            Check("a draw equal to the count wraps to 0", Pick.Slot(3, 3) == 0, ref failures);
            Check("a set of one answers 0 at any draw", Pick.Slot(1, 999) == 0, ref failures);
            Check("the largest draw Random can return lands on count - 1", Pick.Slot(5, 4) == 4, ref failures);
            Check("a negative draw stays inside the set", Pick.Slot(4, -1) is >= 0 and < 4, ref failures);
            Console.WriteLine(failures == 0 ? "[pick] passed" : "[pick] " + failures + " failure(s)");
            return failures;
        }
    }
}
