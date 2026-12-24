using Ck2Net.Api;

namespace Hearthlight.Vocabulary
{
    /// <summary>Choosing one element of a live character container, the C# form of the script's
    /// <c>random_courtier</c> and <c>random_vassal</c>.</summary>
    public static class Pick
    {
        /// <summary>The slot a draw selects from <paramref name="count"/> elements; -1 for an
        /// empty set. Negative counts are empty too, and a draw outside the set wraps.</summary>
        public static int Slot(int count, int draw)
        {
            if (count <= 0)
                return -1;
            return (int)(unchecked((uint)draw) % (uint)count);
        }

        /// <summary>One element drawn from the scope's own random stream. The empty guard runs
        /// before the draw, so an empty set never asks the host for Random(0, 0).</summary>
        public static bool TryPick(CharacterSpan set, Character scope, out Character chosen)
        {
            int count = set.Count;
            if (count <= 0)
            {
                chosen = default;
                return false;
            }
            return At(set, count, scope.Random(0, count), out chosen);
        }

        /// <summary>One element at a handed-in draw, so a test can pin the choice without a
        /// game or a host table.</summary>
        public static bool At(CharacterSpan set, int draw, out Character chosen)
        {
            int count = set.Count;
            if (count <= 0)
            {
                chosen = default;
                return false;
            }
            return At(set, count, draw, out chosen);
        }

        private static bool At(CharacterSpan set, int count, int draw, out Character chosen)
        {
            chosen = default;
            int slot = Slot(count, draw);
            if (slot < 0)
                return false;
            CharacterEnumerator walk = set.GetEnumerator();
            for (int step = 0; step <= slot; step += 1)
            {
                if (!walk.MoveNext())
                    return false;
            }
            chosen = walk.Current;
            return true;
        }
    }
}
