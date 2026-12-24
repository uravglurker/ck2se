using System;
using System.Collections.Generic;
using Ck2Net.Api;

namespace Hearthlight.Vocabulary
{
    /// <summary>A script <c>random_list</c> in C#: weighted arms in declaration order, optional
    /// factor triggers per arm, one draw, at most one arm's effect runs.</summary>
    public sealed class WeightedList
    {
        private sealed class Branch
        {
            internal int Weight;
            internal Action<Character>? Effect;
            internal List<(float Factor, Func<Character, bool>? When)>? Factors { get; set; }
        }

        private readonly List<Branch> _arms = new();

        /// <summary>Appends one arm; a null effect is the script's empty <c>10 = { }</c>.</summary>
        public WeightedList Arm(int weight, Action<Character>? effect = null)
        {
            _arms.Add(new Branch { Weight = weight, Effect = effect });
            return this;
        }

        /// <summary>Multiplies the arm just appended by <paramref name="factor"/> while its
        /// trigger passes - the script's nested <c>modifier = { factor = X trigger = { } }</c>.
        /// A null trigger always passes.</summary>
        public WeightedList Factor(float factor, Func<Character, bool>? when = null)
        {
            if (_arms.Count == 0)
                throw new InvalidOperationException("Factor needs an arm: append one with Arm first");
            Branch arm = _arms[_arms.Count - 1];
            (arm.Factors ??= new List<(float, Func<Character, bool>?)>()).Add((factor, when));
            return this;
        }

        /// <summary>The summed weight of the arms in <paramref name="scope"/>: each arm's base
        /// weight times every passing factor, truncated once and never below zero.</summary>
        public int Total(Character scope)
        {
            int total = 0;
            for (int index = 0; index < _arms.Count; index += 1)
                total += WeightOf(_arms[index], scope);
            return total;
        }

        /// <summary>Runs the arm a handed-in draw selects; a negative draw or a draw at or past
        /// the total runs nothing.</summary>
        public void Run(Character scope, int draw)
        {
            if (draw < 0)
                return;
            for (int index = 0; index < _arms.Count; index += 1)
            {
                int weight = WeightOf(_arms[index], scope);
                if (draw >= weight)
                {
                    draw -= weight;
                    continue;
                }
                _arms[index].Effect?.Invoke(scope);
                return;
            }
        }

        /// <summary>Draws once over the summed weights and runs one arm; a zero total runs none.</summary>
        public void Roll(Character scope)
        {
            int total = Total(scope);
            if (total > 0)
                Run(scope, scope.Random(0, total));
        }

        /// <summary>Builds a list from <paramref name="declare"/> and rolls it once.</summary>
        public static void Roll(Character scope, Action<WeightedList> declare)
        {
            ArgumentNullException.ThrowIfNull(declare);
            var list = new WeightedList();
            declare(list);
            list.Roll(scope);
        }

        private static int WeightOf(Branch arm, Character scope)
        {
            if (arm.Weight <= 0)
                return 0;
            if (arm.Factors == null)
                return arm.Weight;
            float weight = arm.Weight;
            foreach ((float factor, Func<Character, bool>? when) in arm.Factors)
            {
                if (when == null || when(scope))
                    weight *= factor;
            }
            return weight <= 0f ? 0 : (int)weight;
        }
    }
}
