using System;

namespace Ck2Net.Api
{
    /// <summary>The builder handed to <c>net.ScoreValue(name, body)</c> for one scripted score value. Set at most one of Multiply, Add, Set, Wrap or AddAfter; none set is neutral (a new name becomes a multiplier of 1.0, an existing definition is left untouched).</summary>
    public sealed class ScoreValue
    {
        internal ScoreValue(bool exists)
        {
            Exists = exists;
        }

        /// <summary>Whether the engine's scripted score-value name map already holds this exact name (prefilled before the body runs). A name whose block has no script modifier still prefills true and is refused on registration by the anchor rule.</summary>
        public bool Exists { get; }

        /// <summary>Replaces the contribution with <c>value * f(me)</c> at the anchor's position; also defines a new name (a new name starts from a 1.0 base, so its result is f(me)).</summary>
        public Func<Character, double>? Multiply { get; set; }

        /// <summary>Replaces the contribution with <c>value + f(me)</c> (points: 1.0 is one unit).</summary>
        public Func<Character, double>? Add { get; set; }

        /// <summary>Replaces the contribution with the absolute <c>f(me)</c>.</summary>
        public Func<Character, double>? Set { get; set; }

        /// <summary>Wraps the anchor's contribution: <c>f(me, original)</c> receives the original scalar (factor or points according to the anchor class) and returns the replacement applied the same way.</summary>
        public Func<Character, double, double>? Wrap { get; set; }

        /// <summary>Keeps the script modifier's own math, then adds <c>f(me)</c> points.</summary>
        public Func<Character, double>? AddAfter { get; set; }
    }
}
