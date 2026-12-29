namespace Ck2Net.Api
{
    /// <summary>A width and height in game UI units (logical pixels).</summary>
    public readonly struct UiSize
    {
        public UiSize(int width, int height)
        {
            Width = width;
            Height = height;
        }

        public static UiSize Empty => new UiSize(0, 0);

        public int Width { get; }

        public int Height { get; }

        public bool IsEmpty => Width <= 0 || Height <= 0;
    }
}
