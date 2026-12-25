namespace Ck2Net.Api
{
    /// <summary>Side margins in pixels: left, top, right and bottom.</summary>
    public readonly struct UiInsets
    {
        public UiInsets(int all)
            : this(all, all, all, all)
        {
        }

        public UiInsets(int left, int top, int right, int bottom)
        {
            Left = left;
            Top = top;
            Right = right;
            Bottom = bottom;
        }

        public int Left { get; }

        public int Top { get; }

        public int Right { get; }

        public int Bottom { get; }
    }
}
