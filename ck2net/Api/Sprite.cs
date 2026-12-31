namespace Ck2Net.Api
{
    /// <summary>The sprite builder handed to net.Sprite(name, source, body): the declaration
    /// identity is fixed; the options describe how an animated image plays. On a name the
    /// registry already holds the builder starts prefilled from the previous definition's
    /// PlayOnShow and LoopCount; the source always replaces the image.</summary>
    public sealed class Sprite
    {
        internal Sprite(string name, string source)
        {
            Name = name;
            Source = source;
        }

        public string Name { get; }

        public string Source { get; }

        /// <summary>Animated images only. true (default): play while the sprite is visible.
        /// false: stay on frame 0 until something else starts it. An override starts with the
        /// previous definition's value.</summary>
        public bool PlayOnShow { get; set; } = true;

        /// <summary>Animated images only. -1 (default): use the container loop count.
        /// 0: loop forever. n &gt; 0: repeat n times (n + 1 plays). An override starts with the
        /// previous definition's value.</summary>
        public int LoopCount { get; set; } = -1;
    }
}
