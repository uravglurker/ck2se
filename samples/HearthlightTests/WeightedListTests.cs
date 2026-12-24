using System;
using System.Collections.Generic;
using Ck2Net.Api;
using Hearthlight.Vocabulary;

namespace HearthlightTests
{
    /// <summary>
    /// The weighted list, driven with a handed-in draw: no host table, no game, no random
    /// stream. Each case records which arm's effect ran.
    /// </summary>
    internal static class WeightedListTests
    {
        private static readonly List<string> Ran = new();
        private static int _failures;

        private static void Check(string what, bool ok)
        {
            Console.WriteLine("[weighted] " + (ok ? "ok   " : "FAIL ") + what);
            if (!ok)
                _failures += 1;
        }

        private static string Play(WeightedList list, int draw)
        {
            Ran.Clear();
            list.Run(default, draw);
            return Ran.Count == 0 ? "-" : string.Join("+", Ran);
        }

        private static void AddA(Character scope) => Ran.Add("a");

        private static void AddB(Character scope) => Ran.Add("b");

        private static WeightedList Pair() => new WeightedList().Arm(10, AddA).Arm(20, AddB);

        internal static int Run()
        {
            Check("draw 0 of 30 runs the first arm", Play(Pair(), 0) == "a");
            Check("draw 9 of 30 is still the first arm", Play(Pair(), 9) == "a");
            Check("draw 10 of 30 crosses to the second arm", Play(Pair(), 10) == "b");
            Check("draw 29 of 30 is the last slot of the second arm", Play(Pair(), 29) == "b");
            Check("draw 30 runs nothing", Play(Pair(), 30) == "-");
            Check("a negative draw runs nothing", Play(Pair(), -1) == "-");
            Check("an arm with no effect holds its weight and runs nothing", Play(new WeightedList().Arm(10), 5) == "-");
            Check("a zero total runs nothing", Play(new WeightedList().Arm(0, AddA), 0) == "-");
            Check("a negative weight counts as zero", Play(new WeightedList().Arm(-4, AddA).Arm(5, AddB), 0) == "b");

            Check("a factor is applied to the arm it follows", Play(new WeightedList().Arm(10, AddA).Factor(2f).Arm(5, AddB), 19) == "a");
            Check("and the scaled arm ends where 20 ends", Play(new WeightedList().Arm(10, AddA).Factor(2f).Arm(5, AddB), 20) == "b");
            Check("a trait factor that passes scales the arm", Play(new WeightedList().Arm(10, AddA).Factor(3f, _ => true), 29) == "a");
            Check("a trait factor that fails leaves the base weight", Play(new WeightedList().Arm(10, AddA).Factor(3f, _ => false), 10) == "-");
            Check("a factor of zero removes the arm", Play(new WeightedList().Arm(10, AddA).Factor(0f, _ => true).Arm(5, AddB), 0) == "b");
            Check("factors compose in order and truncate 187.5 to 187", Play(new WeightedList().Arm(125, AddA).Factor(0.5f).Factor(3f).Arm(10, AddB), 186) == "a");
            Check("draw 187 crosses to the arm after the truncated weight", Play(new WeightedList().Arm(125, AddA).Factor(0.5f).Factor(3f).Arm(10, AddB), 187) == "b");
            Check("Total sums the scaled weights", new WeightedList().Arm(10, AddA).Factor(2.5f).Arm(4, AddB).Total(default) == 29);

            bool threw = false;
            try
            {
                new WeightedList().Factor(2f);
            }
            catch (InvalidOperationException)
            {
                threw = true;
            }
            Check("Factor with no arm throws", threw);

            Console.WriteLine(_failures == 0 ? "[weighted] passed" : "[weighted] " + _failures + " failure(s)");
            return _failures;
        }
    }
}
